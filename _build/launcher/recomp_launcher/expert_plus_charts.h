// The original drum chart of a converted Clone Hero song, kept in its add-on (<add-on>\clone_hero\notes.mid or
// notes.chart): ForgeTool's own chart has no second kicks, and RB4.exe makes the song's Expert+ from the original's
// (expert_plus.cpp). In the add-on it goes along wherever the add-on is copied, and the original may be gone. Only for
// a song with second kicks.

#pragma once

#include <atomic>
#include <filesystem>
#include <thread>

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
