// The original drum chart of a converted Clone Hero song, kept in its add-on (<add-on>\clone_hero\notes.mid or
// notes.chart): ForgeTool's own chart has no second kicks, and RB4.exe makes the song's Expert+ from the original's
// (expert_plus.cpp). In the add-on it goes along wherever the add-on is copied, and the original may be gone. Only for
// a song with second kicks.

#pragma once

#include <atomic>
#include <filesystem>
#include <thread>
#include <vector>

namespace launcher {

inline constexpr const char* kExpertPlusFolder = "clone_hero";

// Copies the chart of `song` (a Clone Hero song's folder or .sng file) into `addon`. True when it has second kicks and
// was written; `read`: whether there was a chart to look at (false: the original is not there now).
bool KeepExpertPlusChart(const std::filesystem::path& song, const std::filesystem::path& addon, bool* read = nullptr);

// Five-lane drums (Guitar Hero's: snare, yellow cymbal, blue tom, orange cymbal, green tom), which Onyx makes into Pro
// Drums with their cymbals. It takes the orange lane for the green one and the green for the orange in a notes.mid
// whose song.ini does not say five_lane_drums, and in a notes.chart whose song.ini does: the crash cymbal is a tom then,
// and the floor tom a cymbal. Those are put right in `project_midi`, the notes.mid Onyx's import made of `song`; how
// many notes were.
size_t FixFiveLaneDrums(const std::filesystem::path& song, const std::filesystem::path& project_midi);

// Whether a song's drums are a Guitar Hero kit's five lanes, by its song.ini and its chart.
enum class DrumLanes {
  kNone,    // no drums, or nothing says so: four lanes
  kTold,    // its song.ini has five_lane_drums, whichever way
  kFive,    // it does not, and they are
  kUnsure,  // the fifth lane has notes, but it has Rock Band's cymbals too, or only a few stray ones
};
DrumLanes DrumLanesOf(const std::filesystem::path& song);

// A song of kFive that never plays the fifth lane (a Guitar Hero game's, by its icon) comes out of Onyx's import as four
// lanes, all toms: `project` (its song.yml and notes.mid) made five lanes. How many notes changed their lane; 0 for others.
size_t MakeFiveLaneProject(const std::filesystem::path& song, const std::filesystem::path& project);

// The orange cymbal is the green one in the project's Rock Band chart. A song.ini's drum_fallback_blue (on Guitar Hero World
// Tour's songs, as that game played them on four pads) made it the blue one, and a song had no green cymbal at all. Whether
// it did.
bool MakeCrashesGreen(const std::filesystem::path& project);

// Overdrive starts with the hit that ends a drum fill, and the game has only the fills a chart marks (MIDI notes 120 to 124).
// A chart with Overdrive but no fill (Guitar Hero's, many of Clone Hero's) could never start it on the drums: it gets fills
// in the project's notes.mid, a measure long, about every four measures. How many.
size_t AddDrumFills(const std::filesystem::path& project_midi);

// "five_lane_drums = True" put into the song.ini of the songs that need it (kFive), for Clone Hero too and for songs
// made before the launcher did it itself.
struct FiveLaneSearch {
  std::vector<std::filesystem::path> songs;  // the folders of those that need it
  int looked = 0, told = 0, unsure = 0;
  int packed = 0;  // .sng files that would need it: they are not changed
};
FiveLaneSearch FindFiveLaneSongs(const std::filesystem::path& folder, const std::atomic<bool>& stop);
struct FiveLaneResult {
  int changed = 0, failed = 0;
};
// Each song.ini as it was is kept in <launcher>\clone_hero\five_lane, for the undo.
FiveLaneResult AddFiveLaneTag(const std::filesystem::path& exe_dir, const std::vector<std::filesystem::path>& songs,
                              const std::atomic<bool>& stop);
int FiveLaneTagsAdded(const std::filesystem::path& exe_dir);
FiveLaneResult UndoFiveLaneTags(const std::filesystem::path& exe_dir, const std::atomic<bool>& stop);

// The songs converted before that: once for each song of the library's index whose original is still there, on a thread
// of its own. Stopped, it goes on at the launcher's next start.
class ExpertPlusCharts {
 public:
  ~ExpertPlusCharts() { Stop(); }
  void Start(const std::filesystem::path& exe_dir);
  void Stop();

 private:
  std::thread thread_;
  std::atomic<bool> stop_{false};
};

}  // namespace launcher
