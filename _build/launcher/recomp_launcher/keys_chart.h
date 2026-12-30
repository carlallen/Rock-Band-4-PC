// Rock Band 3's keys, which Rock Band 4 has no part for: a song's PART KEYS made into two more charts of it, one with
// the keys in the bass's place and one with them in the guitar's, kept in its add-on (<add-on>\keys\bass and
// \keys\guitar, <song>.rbmid_ps4). RB4.exe lists KEYS in the part picker for a song that has them, and reads that chart
// when it is chosen (keys_chart.cpp there). The song's own chart stays as ForgeTool made it.

#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace launcher {

inline constexpr const char* kKeysFolder = "keys";

// The MIDI file `midi` (its bytes) with the notes, solos and overdrive of its PART KEYS in the track `part` ("PART BASS"
// or "PART GUITAR"), whose animation stays. Empty without keys, or without that track.
std::string KeysAs(const std::string& midi, const std::string& part);

// `made`, a chart (.rbmid_ps4) of KeysAs's MIDI file, with every other part as the song's own chart `own` has it. Empty
// when the two are not of the same song.
std::string WithOwnParts(const std::string& own, const std::string& made, const std::string& part);

// Writes them into `addon`, made of the package `con` (rb3con); `convert` runs ForgeTool's mid2rbmid on a file. How many
// of its songs have keys.
int AddKeysCharts(const std::filesystem::path& con, const std::filesystem::path& addon, const std::filesystem::path& work,
                  const std::function<bool(const std::filesystem::path& midi, const std::filesystem::path& chart)>& convert);

}  // namespace launcher
