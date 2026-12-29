// The Clone Hero library of a PlayStation 4 game (the DLC tab's "Clone Hero songs" folder): each of its songs made once
// into an add-on of the game's by ForgeTool's ch2folder (its chart, song data and encoded audio), in
// addcont\<title ID>\<source>, under its folder's source (Clone Hero unless set). At the
// launcher's start the folder is read again: songs that are new or have other files are made (never the ones made before,
// whichever launcher made them), the add-ons of songs deleted from
// it are deleted. The songs of a folder chosen before stay in the game, unless the player has them removed when
// choosing another. Nothing is ever converted while the game plays.

#pragma once

#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "convert.h"

namespace launcher {

// The folder chosen (rb4_clone_hero.txt next to the launcher); empty when none.
std::filesystem::path CloneHeroFolder(const std::filesystem::path& exe_dir);
void SaveCloneHeroFolder(const std::filesystem::path& exe_dir, const std::filesystem::path& folder);

// The import's own folder next to the launcher (clone_hero\): its index, the .sng files' stems (stems\<key>), its work.
std::filesystem::path CloneHeroData(const std::filesystem::path& exe_dir);
// A song's key: its path's hash (16 hex digits), the name of its stems' folder.
std::string CloneHeroKey(const std::filesystem::path& song);

// The library's folders' own sources (clone_hero\sources.txt, "folder<TAB>Source name" lines): a song anywhere in one
// of the library's top-level folders goes under that folder's source, the others under Clone Hero. The add-on of a song
// whose source changed takes it at the next reading. Folders and names in UTF-8.
std::map<std::string, std::string> CloneHeroSources(const std::filesystem::path& exe_dir);
void SaveCloneHeroSources(const std::filesystem::path& exe_dir, const std::map<std::string, std::string>& sources);
// The library's top-level folders (their names, sorted).
std::vector<std::string> CloneHeroTopFolders(const std::filesystem::path& exe_dir);
// A typed source as its code and the name the game shows (convert.h's SourceCode and KnownSource): "Clone Hero" when empty.
std::pair<std::string, std::string> CloneHeroSourceOf(std::string name);

struct CloneHeroScan {
  std::vector<ConvertSource> to_make;  // new, or with other files than when they were made
  int known = 0;                       // made before (or failed before), unchanged
  int removed = 0;                     // no longer in the folder: their add-ons deleted
  int kept = 0;                        // of a folder chosen before, still in the game
  bool available = true;               // false: the folder is not there (a drive unplugged): nothing deleted
};
// Reads the folder against the index (a thread's work: a big library takes a while). `remove_others`: the songs of
// folders chosen before go too.
CloneHeroScan ScanCloneHero(const std::filesystem::path& exe_dir, bool remove_others = false);
// How many songs in the game are not from `folder`.
int CloneHeroSongsOutside(const std::filesystem::path& exe_dir, const std::filesystem::path& folder);
// The songs made (the index): their add-on folders' names and the songs' paths, UTF-8.
std::vector<std::pair<std::string, std::string>> CloneHeroMadeSongs(const std::filesystem::path& exe_dir);
// Records what a conversion of the library made, and what failed (not tried again until it changes): while it runs too, as
// a launcher closed or updated meanwhile would make them all again. `saved`: the numbers of the songs recorded already.
void SaveCloneHeroIndex(const std::filesystem::path& exe_dir, const Conversion::Progress& made, std::set<size_t>& saved);

}  // namespace launcher
