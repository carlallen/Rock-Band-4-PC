// The Clone Hero library of a PlayStation 4 game: see clone_hero_library.h.

#include "clone_hero_library.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>

#include "dlc.h"
#include "launcher_log.h"

namespace launcher {
namespace {

namespace fs = std::filesystem;

std::string Utf8(const fs::path& path) {
  const std::u8string text = path.u8string();
  return std::string(text.begin(), text.end());
}

fs::path PathOfUtf8(const std::string& text) { return fs::path(std::u8string(text.begin(), text.end())); }

// What a song is now: a .sng's size and time; a folder's files' count, sizes and newest time (its chart, ini, audio),
// and kMade. Songs made before kMade have no sound in the game: only those are made again. Leave it as it is for a better
// converter: the players' whole libraries would be made again.
constexpr const char* kMade = "enc1";  // audio encoded (stem moggs no longer play), with band animation
// A Rock Band 3 package's, in its place: it tells the index's packages from its Clone Hero songs.
constexpr const char* kMadeOfCon = "con1";
// Its stamp: its size and a hash of its header's first KB, where an STFS package has the hashes of its hash tables and so
// of all it holds. A chart corrected in it changes that, often not its size (whole blocks); a copy's other time does not.
std::string ConStamp(const fs::path& package) {
  std::error_code ec;
  const uint64_t bytes = fs::file_size(package, ec);
  char header[0x400] = {};
  std::ifstream(package, std::ios::binary).read(header, sizeof(header));
  uint64_t hash = 14695981039346656037ull;  // FNV-1a
  for (const char c : header) hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ull;
  char text[96];
  std::snprintf(text, sizeof(text), "1:%llu:%016llx:%s", (unsigned long long)(ec ? 0 : bytes), (unsigned long long)hash,
                kMadeOfCon);
  return text;
}
std::string Stamp(const ConvertSource& source) {
  if (source.con) return ConStamp(source.path);
  std::error_code ec;
  uint64_t count = 0, bytes = 0;
  int64_t newest = 0;
  auto add = [&](const fs::path& file) {
    std::error_code file_ec;
    const auto size = fs::file_size(file, file_ec);
    const auto time = fs::last_write_time(file, file_ec);
    if (file_ec) return;
    ++count;
    bytes += size;
    newest = std::max<int64_t>(newest, time.time_since_epoch().count());
  };
  if (source.sng) {
    add(source.path);
  } else {
    for (fs::directory_iterator it(source.path, ec), end; !ec && it != end; it.increment(ec)) {
      if (it->is_regular_file(ec)) add(it->path());
    }
  }
  char text[96];
  std::snprintf(text, sizeof(text), "%llu:%llu:%lld:%s", (unsigned long long)count, (unsigned long long)bytes,
                (long long)newest, kMade);
  return text;
}

// Whether a stamp is a Rock Band 3 package's.
bool IsConStamp(const std::string& stamp) { return stamp.ends_with(std::string(":") + kMadeOfCon); }

// What of a stamp says that a song is another one: its files' count and sizes. Not their time: a copied or synchronized
// library has other times and the same songs.
std::string Content(const std::string& stamp) {
  const size_t made = stamp.rfind(':');
  const size_t sizes = made == std::string::npos ? made : stamp.find(':', stamp.find(':') + 1);
  if (IsConStamp(stamp)) return stamp;
  return made != std::string::npos && stamp.substr(made + 1) == kMade ? stamp.substr(0, sizes) : "old " + stamp;
}

// The index (clone_hero\index.txt): "stamp<TAB>add-on folder<TAB>source code<TAB>song path" a line; the folder empty
// for a song that failed. (Lines of 0.4.9 had no source code: Clone Hero's.)
struct Entry {
  std::string stamp, folder, origin = "clone_hero";
};
using Index = std::map<std::string, Entry>;  // by the song's path (UTF-8)

fs::path IndexPath(const fs::path& exe_dir) { return CloneHeroData(exe_dir) / "index.txt"; }

Index LoadIndex(const fs::path& exe_dir) {
  Index index;
  std::ifstream in(IndexPath(exe_dir), std::ios::binary);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::vector<std::string> fields;
    for (size_t at = 0;;) {
      const size_t tab = line.find('\t', at);
      fields.push_back(line.substr(at, tab == std::string::npos ? std::string::npos : tab - at));
      if (tab == std::string::npos) break;
      at = tab + 1;
    }
    if (fields.size() == 3) index[fields[2]] = {fields[0], fields[1]};
    if (fields.size() == 4) index[fields[3]] = {fields[0], fields[1], fields[2]};
  }
  return index;
}

void SaveIndex(const fs::path& exe_dir, const Index& index) {
  std::error_code ec;
  fs::create_directories(CloneHeroData(exe_dir), ec);
  const fs::path path = IndexPath(exe_dir);
  fs::path part = path;
  part += ".part";
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    for (const auto& [song, entry] : index) {
      out << entry.stamp << '\t' << entry.folder << '\t' << entry.origin << '\t' << song << '\n';
    }
  }
  fs::rename(part, path, ec);
}

std::string ReadMark(const fs::path& addon, Entry& entry);  // below

// A song's add-on, wherever the game's add-ons folders have it (addcont\<title ID>\<source>\<folder>), and its stems
// (not when the song was just made again).
void RemoveSong(const fs::path& exe_dir, const std::string& song, const std::string& folder, bool stems = true) {
  std::error_code ec;
  if (!folder.empty()) {
    const fs::path name = PathOfUtf8(folder);
    // In the player's own folder only what the launcher made there: it has its mark, or all goes there.
    if (const fs::path own = DlcLibraryFolder(exe_dir); !own.empty()) {
      Entry mark;
      const fs::path addon = FindAddOn(own, name);
      if (!addon.empty() && (InstallsToLibrary(exe_dir) || !ReadMark(addon, mark).empty())) {
        const fs::path group = addon.parent_path();
        fs::remove_all(addon, ec);
        if (group != own && fs::is_empty(group, ec)) fs::remove(group, ec);
      }
    }
    for (const fs::path& top : {DlcFolder(exe_dir), DisabledDlcFolder(exe_dir)}) {
      fs::remove_all(top / name, ec);
      for (fs::directory_iterator it(top, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code inner;
        if (!it->is_directory(inner) || fs::exists(it->path() / "sce_sys" / "param.sfo", inner)) continue;
        if (fs::is_directory(it->path() / name, inner)) {
          fs::remove_all(it->path() / name, inner);
          if (fs::is_empty(it->path(), inner)) fs::remove(it->path(), inner);
        }
      }
    }
  }
  if (stems) fs::remove_all(CloneHeroData(exe_dir) / "stems" / CloneHeroKey(PathOfUtf8(song)), ec);
  Log("clone hero: %s removed (add-on %s)", song.c_str(), folder.empty() ? "none" : folder.c_str());
}

// Whether another song of the index has the same add-on: two copies of a package do, and it stays while one is there.
bool IsShared(const Index& index, const std::string& song, const std::string& folder) {
  return !folder.empty() && std::any_of(index.begin(), index.end(), [&](const auto& other) {
    return other.first != song && other.second.folder == folder;
  });
}

// Whether a file is gone, not only out of reach (a folder that could not be read, a drive that dropped out).
bool IsGone(const fs::path& file) {
  std::error_code ec;
  return fs::status(file, ec).type() == fs::file_type::not_found;
}

// Whether a song's path is in the folder.
bool IsIn(const fs::path& song, const fs::path& folder) {
  const fs::path relative = song.lexically_relative(folder);
  return !relative.empty() && *relative.begin() != "..";
}

// A song's name with its stamp: a library moved or copied elsewhere has the same songs, not made again.
std::string Identity(const std::string& stamp, const fs::path& song) { return Content(stamp) + '\t' + Utf8(song.filename()); }

// The same in the add-on itself (clone_hero.txt: its stamp, its source's code, its song's file or folder name), for a
// launcher without the index: a new folder of the launcher's with the add-ons of the one before.
void WriteMark(const fs::path& addon, const Entry& entry, const fs::path& song) {
  const std::string text = entry.stamp + '\t' + entry.origin + '\t' + Utf8(song.filename()) + '\n';
  const fs::path file = addon / "clone_hero.txt";
  std::string now;
  std::getline(std::ifstream(file, std::ios::binary), now);
  if (now + '\n' != text) std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
}
// Its identity, empty without a mark.
std::string ReadMark(const fs::path& addon, Entry& entry) {
  std::string line;
  std::getline(std::ifstream(addon / "clone_hero.txt", std::ios::binary), line);
  const size_t first = line.find('\t');
  const size_t second = first == std::string::npos ? first : line.find('\t', first + 1);
  if (second == std::string::npos) return {};
  entry = {line.substr(0, first), Utf8(addon.filename()), line.substr(first + 1, second - first - 1)};
  return Content(entry.stamp) + '\t' + line.substr(second + 1);
}

// A folder chosen, kept in a file of one line; empty when none.
fs::path ReadFolder(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  std::string line;
  std::getline(in, line);
  while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
  return line.empty() ? fs::path() : PathOfUtf8(line);
}

}  // namespace

fs::path CloneHeroFolder(const fs::path& exe_dir) { return ReadFolder(exe_dir / "rb4_clone_hero.txt"); }

void SaveCloneHeroFolder(const fs::path& exe_dir, const fs::path& folder) {
  std::ofstream(exe_dir / "rb4_clone_hero.txt", std::ios::binary | std::ios::trunc) << Utf8(folder) << '\n';
}

fs::path Rb3conFolder(const fs::path& exe_dir) { return ReadFolder(exe_dir / "rb4_rb3con.txt"); }

void SaveRb3conFolder(const fs::path& exe_dir, const fs::path& folder) {
  std::ofstream(exe_dir / "rb4_rb3con.txt", std::ios::binary | std::ios::trunc) << Utf8(folder) << '\n';
}

fs::path CloneHeroData(const fs::path& exe_dir) { return exe_dir / "clone_hero"; }

std::map<std::string, std::string> CloneHeroSources(const fs::path& exe_dir) {
  std::map<std::string, std::string> sources;
  std::ifstream in(CloneHeroData(exe_dir) / "sources.txt", std::ios::binary);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const size_t tab = line.find('\t');
    if (tab != std::string::npos && tab + 1 < line.size()) sources[line.substr(0, tab)] = line.substr(tab + 1);
  }
  return sources;
}

void SaveCloneHeroSources(const fs::path& exe_dir, const std::map<std::string, std::string>& sources) {
  std::error_code ec;
  fs::create_directories(CloneHeroData(exe_dir), ec);
  std::ofstream out(CloneHeroData(exe_dir) / "sources.txt", std::ios::binary | std::ios::trunc);
  for (const auto& [folder, name] : sources) {
    const auto [code, shown] = CloneHeroSourceOf(name);
    if (code == "clone_hero") continue;  // empty or Clone Hero itself: nothing to keep
    out << folder << '\t' << name << '\n';
    SaveSourceName(exe_dir, code, shown);  // the name the game's song list shows
  }
}

std::vector<std::string> CloneHeroTopFolders(const fs::path& exe_dir) {
  std::vector<std::string> folders;
  std::error_code ec;
  for (fs::directory_iterator it(CloneHeroFolder(exe_dir), ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code inner;
    if (it->is_directory(inner)) folders.push_back(Utf8(it->path().filename()));
  }
  std::sort(folders.begin(), folders.end());
  return folders;
}

std::pair<std::string, std::string> CloneHeroSourceOf(std::string name) {
  while (!name.empty() && name.back() == ' ') name.pop_back();
  while (!name.empty() && name.front() == ' ') name.erase(name.begin());
  std::string code = SourceCode(name);
  KnownSource(name, &code, &name);
  if (code.empty()) return {"clone_hero", "Clone Hero"};
  return {code, name};
}

std::string CloneHeroKey(const fs::path& song) {
  uint64_t hash = 1469598103934665603ull;  // FNV-1a
  for (const char c : Utf8(song)) hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ull;
  char text[17];
  std::snprintf(text, sizeof(text), "%016llx", (unsigned long long)hash);
  return text;
}

int CloneHeroSongsOutside(const fs::path& exe_dir, const fs::path& folder, bool con) {
  const Index index = LoadIndex(exe_dir);
  return int(std::count_if(index.begin(), index.end(), [&](const auto& song) {
    return IsConStamp(song.second.stamp) == con && !song.second.folder.empty() && !IsIn(PathOfUtf8(song.first), folder);
  }));
}

CloneHeroScan ScanCloneHero(const fs::path& exe_dir, bool remove_others, bool remove_other_rb3cons) {
  CloneHeroScan scan;
  const fs::path folder = CloneHeroFolder(exe_dir), con_folder = Rb3conFolder(exe_dir);
  std::error_code ec;
  auto there = [&](const fs::path& chosen, bool& available) {
    available = chosen.empty() || fs::is_directory(chosen, ec);
    if (!available) Log("clone hero: %s is not there: nothing of it made or removed", Utf8(chosen).c_str());
    return available && !chosen.empty();
  };
  const bool read_songs = there(folder, scan.available), read_cons = there(con_folder, scan.rb3con_available);
  if (!read_songs && !read_cons) return scan;
  Index index = LoadIndex(exe_dir);
  const std::map<std::string, std::string> sources = CloneHeroSources(exe_dir);
  std::set<std::string> seen;
  std::map<std::string, std::string> others;  // the songs of folders chosen before, by their identity
  for (const auto& [song, entry] : index) {
    const fs::path path = PathOfUtf8(song);
    if (!entry.folder.empty() && !IsIn(path, IsConStamp(entry.stamp) ? con_folder : folder)) others.emplace(Identity(entry.stamp, path), song);
  }
  // Where each add-on made is, for the names of the charters: songs made before had none.
  std::map<std::string, fs::path> made;
  for (const fs::path& top : AddOnFolders(exe_dir)) {
    for (fs::directory_iterator group(top, ec), end; !ec && group != end; group.increment(ec)) {
      std::error_code inner;
      if (fs::exists(group->path() / "sce_sys" / "param.sfo", inner)) {
        made.emplace(Utf8(group->path().filename()), group->path());
        continue;
      }
      for (fs::directory_iterator song(group->path(), inner), last; !inner && song != last; song.increment(inner)) {
        made.emplace(Utf8(song->path().filename()), song->path());
      }
    }
    ec.clear();
  }
  // The add-ons that the index does not know.
  std::map<std::string, Entry> marked;
  {
    std::set<std::string> known;
    for (const auto& [song, entry] : index) known.insert(entry.folder);
    for (const auto& [name, addon] : made) {
      Entry entry;
      if (known.count(name)) continue;
      if (const std::string identity = ReadMark(addon, entry); !identity.empty()) marked.emplace(identity, entry);
    }
  }
  // The Clone Hero songs of the one folder, the Rock Band 3 packages of the other (each only its own kind).
  std::vector<ConvertSource> sources_found;
  if (read_songs) sources_found = FindConvertSources(folder);
  std::erase_if(sources_found, [](const ConvertSource& source) { return source.con; });
  if (read_cons) {
    for (ConvertSource& source : FindConvertSources(con_folder)) {
      if (source.con) sources_found.push_back(std::move(source));
    }
  }
  for (ConvertSource& source : sources_found) {
    const std::string key = Utf8(source.path);
    seen.insert(key);
    // Its source: its top-level folder's, else Clone Hero.
    // (A package's songs keep their own.)
    if (!source.con) {
      const fs::path relative = source.path.lexically_relative(folder);
      const auto top = relative.empty() || relative.begin() == relative.end() ? sources.end()
                                                                                : sources.find(Utf8(*relative.begin()));
      source.origin = CloneHeroSourceOf(top == sources.end() ? std::string() : top->second).first;
    }
    const std::string stamp = Stamp(source);
    if (const auto other = others.find(Identity(stamp, source.path)); other != others.end() && !index.count(key)) {
      index[key] = index[other->second];
      index.erase(other->second);
      others.erase(other);
    }
    if (const auto mark = marked.find(Identity(stamp, source.path)); mark != marked.end() && !index.count(key)) {
      index[key] = mark->second;
      marked.erase(mark);
    }
    const auto it = index.find(key);
    if (it != index.end() && Content(it->second.stamp) == Content(stamp)) {
      if (const auto addon = made.find(it->second.folder); addon != made.end()) {
        WriteCharter(addon->second, source.charter);
        WriteMark(addon->second, it->second, source.path);
      }
      // Only its source changed: the made add-on takes it (nothing made again, also when it cannot: tried again at the
      // next reading); a song that failed keeps failing.
      if (it->second.origin != source.origin &&
          (it->second.folder.empty() || ChangeSongOrigin(exe_dir, it->second.folder, source.origin))) {
        it->second.origin = source.origin;
      }
      ++scan.known;
      continue;
    }
    if (source.con && it != index.end()) source.replaces = it->second.folder;
    scan.to_make.push_back(std::move(source));
  }
  for (auto it = index.begin(); it != index.end();) {
    if (seen.count(it->first)) {
      ++it;
      continue;
    }
    const bool con = IsConStamp(it->second.stamp);
    const fs::path path = PathOfUtf8(it->first);
    const bool other = !IsIn(path, con ? con_folder : folder);
    // Of a folder that is not there, or a package that could not be read just now (being copied): it stays.
    if (!other && (!(con ? read_cons : read_songs) || (con && !IsGone(path)))) {
      ++scan.kept;
      ++it;
      continue;
    }
    if (other && !(con ? remove_other_rb3cons : remove_others) && !it->second.folder.empty()) {
      ++scan.kept;
      ++it;
      continue;
    }
    if (!other || !it->second.folder.empty()) {
      if (!con || !IsShared(index, it->first, it->second.folder)) RemoveSong(exe_dir, it->first, it->second.folder);
      ++scan.removed;
    }
    it = index.erase(it);
  }
  SaveIndex(exe_dir, index);
  Log("clone hero: %s, rb3con: %s: %d to make, %d made before, %d removed, %d kept", Utf8(folder).c_str(),
      Utf8(con_folder).c_str(), int(scan.to_make.size()), scan.known, scan.removed, scan.kept);
  return scan;
}

std::vector<std::pair<std::string, std::string>> CloneHeroMadeSongs(const fs::path& exe_dir) {
  std::vector<std::pair<std::string, std::string>> made;
  for (const auto& [song, entry] : LoadIndex(exe_dir)) {
    if (!entry.folder.empty() && !IsConStamp(entry.stamp)) made.emplace_back(entry.folder, song);
  }
  return made;
}

void SaveCloneHeroIndex(const fs::path& exe_dir, const Conversion::Progress& made, std::set<size_t>& saved) {
  Index index = LoadIndex(exe_dir);
  const size_t before = saved.size();
  for (size_t i = 0; i < made.songs.size(); ++i) {
    const Conversion::Song& song = made.songs[i];
    const bool ended = song.state == Conversion::SongState::kDone || song.state == Conversion::SongState::kFailed;
    if (!ended || !saved.insert(i).second) continue;
    const std::string key = Utf8(song.source.path);
    if (song.state == Conversion::SongState::kDone) {
      // A song made again under another add-on name: its earlier add-on goes.
      const auto it = index.find(key);
      if (it != index.end() && !it->second.folder.empty() && it->second.folder != song.output &&
          !(song.source.con && IsShared(index, key, it->second.folder))) {
        RemoveSong(exe_dir, key, it->second.folder, false);
      }
      // The same song kept from another folder has the same add-on: this one's now.
      // (Packages may share one: see IsShared. Forgetting the other would make it again at every start.)
      if (!song.source.con) std::erase_if(index, [&](const auto& other) { return other.second.folder == song.output; });
      index[key] = {Stamp(song.source), song.output, song.source.origin};
    } else if (song.state == Conversion::SongState::kFailed) {
      // A changed package that failed: its earlier add-on is still in the game, and still this package's.
      index[key] = {Stamp(song.source), song.source.replaces, song.source.origin};
    }
  }
  if (saved.size() != before) SaveIndex(exe_dir, index);
}

}  // namespace launcher
