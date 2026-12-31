// The songs the web page lists: what the game's files say of each one. Read only.
//
// A song's folder, songs\<name>\, has a <name>.songdta_ps4 beside its chart: a record of the game's, the one version
// 2.21 fills at 40f27b70, 4 bytes further in the file. Its texts are UTF-8, zero-terminated:
//
//   10 its source (18 bytes)   24 title (256)   124 artist (256)   224 album (256)   32c year (4)   330 genre (64)
//   370 its length (a float)   374 378 37c 380 how hard guitar, bass, vocals and drums are (floats)   392 a cover
//   3b1 its short name (64), which the game's own lists use
//
// How hard a part is, is 0 for a song without it (40f29120). The game shows it as 0 to 6: how many of the part's six
// steps it is above (40f31cd0, the steps at 4133ccf0). Which part is which: the game's own properties, "difficulty_guitar"
// and the others (40a31010).

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace launcher::web {

enum Part { kGuitar, kBass, kDrums, kVocals, kPartCount };

struct Song {
  std::string name;  // the short name
  std::string title, artist, album, genre;
  std::string source;  // the name of where it comes from ("Rock Band 3", "Customs")
  std::string pack;    // the title of its add-on, when that one has several songs
  int year = 0;        // 0: not told
  double length_ms = 0.0;
  bool cover = false;
  std::array<int, kPartCount> level{-1, -1, -1, -1};  // 0 to 6; -1: the song lacks the part
};

struct Library {
  std::vector<Song> songs;  // by title
  std::map<std::string, size_t> by_name;
  std::string json;      // the page's list
  std::string revision;  // changes with it
  const Song* Find(const std::string& name) const {
    const auto it = by_name.find(name);
    return it == by_name.end() ? nullptr : &songs[it->second];
  }
};

// The record's song; false when it is not one. `file_name`: the file's name without its extension.
bool ParseSong(const std::string& record, const std::string& file_name, Song* song, std::string* source_code);

// Every song of the game's folder: its own (assets\), its add-ons (addcont\) and those of the player's folder that are
// on (rb4_addons.txt). Takes seconds: on a thread of its own; `stop` ends it early. `source_name`: a source code's name.
std::shared_ptr<const Library> ReadLibrary(const std::filesystem::path& exe_dir, const std::string& title_id,
                                           const std::function<std::string(const std::string&)>& source_name,
                                           const std::atomic<bool>& stop);

// `text` as UTF-8: as it is when it is already, else read as Latin-1.
std::string ValidUtf8(const std::string& text);

}  // namespace launcher::web
