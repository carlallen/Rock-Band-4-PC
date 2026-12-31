// The Convert tab's work (convert.h): finding Clone Hero songs, and Onyx run for each.

#include "convert.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <regex>
#include <sstream>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include "posix.h"
#endif

#include "clone_hero_library.h"
#include "dlc.h"
#include "expert_plus_charts.h"
#include "keys_chart.h"
#include "launcher_log.h"
#ifndef _WIN32
#include "venue.h"
#endif

namespace launcher {
namespace {

namespace fs = std::filesystem;

constexpr int kMaxDepth = 6;
constexpr size_t kMaxSongs = 50000;  // a whole Clone Hero library (clone_hero_library.cpp)

std::string Utf8Of(const fs::path& path) {
  const std::u8string text = path.u8string();
  return std::string(text.begin(), text.end());
}

// A song takes some hundred MB while it is made, and a few are made at once: none is started with less than this free,
// and one that failed with less than the other is taken as failed for that.
constexpr std::uintmax_t kRoomToStart = 3ull << 30;
constexpr std::uintmax_t kRoomLeft = 1ull << 30;

// The first of `folders` on a drive with less than `least` bytes free: its drive ("E:"; elsewhere the folder), else "".
std::string FullDrive(std::initializer_list<fs::path> folders, std::uintmax_t least) {
  for (const fs::path& folder : folders) {
    std::error_code ec;
    const fs::space_info space = fs::space(folder, ec);
    if (!ec && space.available < least) return Utf8Of(folder.has_root_name() ? folder.root_name() : folder);
  }
  return {};
}

// What a song was made of, out of its work folder: some hundred MB. Its logs stay, for a look.
void KeepLogsOnly(const fs::path& folder) {
  std::error_code ec;
  std::vector<fs::path> rest;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code file_ec;
    if (it->path().extension() != ".log" || !it->is_regular_file(file_ec)) rest.push_back(it->path());
  }
  for (const fs::path& path : rest) fs::remove_all(path, ec);
  fs::remove(folder, ec);  // only when nothing is left in it
}

// The same for all that earlier conversions left in `work`: a folder for each song, named by its number.
void ClearEarlierWork(const fs::path& work) {
  std::error_code ec;
  std::vector<fs::path> folders;
  for (fs::directory_iterator it(work, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string name = Utf8Of(it->path().filename());
    std::error_code file_ec;
    if (name.find_first_not_of("0123456789") == std::string::npos && it->is_directory(file_ec)) folders.push_back(it->path());
  }
  for (const fs::path& folder : folders) KeepLogsOnly(folder);
}

// Windows lets nobody rename a folder while a program has a file or a folder in it open, and an antivirus, the search
// index or an Explorer window looks into a new one right after it is written: a moment later it can be renamed.
bool HeldOpen(const std::error_code& ec) {
#ifdef _WIN32
  if (ec.value() == ERROR_ACCESS_DENIED || ec.value() == ERROR_SHARING_VIOLATION || ec.value() == ERROR_DIR_NOT_EMPTY) return true;
#endif
  return ec == std::errc::permission_denied;
}

// A finished song's folder `part` to `target`, in place of what is there. Tried for some seconds while something holds
// one of them open; then copied, which that does not keep from it.
void MoveIntoPlace(const fs::path& part, const fs::path& target, const std::atomic<bool>& cancel, std::error_code& ec) {
  constexpr auto kMost = std::chrono::seconds(5);
  const auto start = std::chrono::steady_clock::now();
  int tries = 0;
  for (;;) {
    ++tries;
    fs::remove_all(target, ec);
    if (!ec) fs::rename(part, target, ec);
    if (!ec) {
      if (tries > 1) Log("convert: %s was held open by another program: in place after %d tries", Utf8Of(target).c_str(), tries);
      return;
    }
    if (!HeldOpen(ec) || cancel || std::chrono::steady_clock::now() - start > kMost) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(std::min(50 * tries, 500)));
  }
  if (!HeldOpen(ec)) return;
  const std::string why = ec.message();
  fs::copy(part, target, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
  std::error_code ignored;
  if (ec) {
    fs::remove_all(target, ignored);  // no half song
    return;
  }
  // What is still held of it stays for now, but not as an add-on: that is what its param.sfo makes it.
  fs::remove(part / "sce_sys" / "param.sfo", ignored);
  for (int i = 0; i < 10; ++i) {
    fs::remove_all(part, ignored);
    if (!ignored) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  Log("convert: %s: held open by another program (%s): copied into place", Utf8Of(target).c_str(), why.c_str());
}

fs::path PathOf(const std::string& utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }

std::string Lower(std::string text) {
  for (char& c : text) c = char(std::tolower(static_cast<unsigned char>(c)));
  return text;
}

std::string Trim(std::string text) {
  const char* space = " \t\r\n";
  size_t first = text.find_first_not_of(space);
  if (first == std::string::npos) return {};
  return text.substr(first, text.find_last_not_of(space) - first + 1);
}

// A charter's name without its colors ("<color=#FF0000>Name</color>") and quotes, 60 letters at most.
std::string CharterName(const std::string& written) {
  std::string name;
  for (size_t i = 0; i < written.size(); ++i) {
    if (written[i] == '<') {
      const size_t end = written.find('>', i);
      if (end != std::string::npos) {
        i = end;
        continue;
      }
    }
    const unsigned char c = static_cast<unsigned char>(written[i]);
    if (c >= 0x20 && c != '"') name += written[i];
  }
  if (name.size() > 60) {
    size_t cut = 60;
    while (cut > 0 && (static_cast<unsigned char>(name[cut]) & 0xC0) == 0x80) --cut;
    name.resize(cut);
  }
  return Trim(name);
}

// song.ini's [song] section (Phase Shift's format; "[Song]" in some), its name and artist.
void ReadSongIni(const fs::path& ini, ConvertSource& source) {
  std::ifstream in(ini, std::ios::binary);
  std::string line;
  bool in_song = false;
  bool first = true;
  while (std::getline(in, line)) {
    if (first && line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3);
    first = false;
    line = Trim(line);
    if (line.empty() || line[0] == ';' || line[0] == '#') continue;
    if (line.front() == '[') {
      in_song = Lower(line) == "[song]";
      continue;
    }
    if (!in_song) continue;
    size_t equals = line.find('=');
    if (equals == std::string::npos) continue;
    const std::string key = Lower(Trim(line.substr(0, equals)));
    const std::string value = Trim(line.substr(equals + 1));
    if (key == "name" && !value.empty()) source.title = value;
    if (key == "artist") source.artist = value;
    if (key == "charter" || (key == "frets" && source.charter.empty())) source.charter = CharterName(value);
  }
}

// A .sng file (Clone Hero's SNGPKG): "SNGPKG", its version (u32), a 16-byte mask, then its metadata (u64 length,
// u64 count, then for each a u32-length key and a u32-length value), all little-endian.
bool ReadSngHeader(const fs::path& sng, ConvertSource& source) {
  std::ifstream in(sng, std::ios::binary);
  char magic[6];
  if (!in.read(magic, 6) || std::memcmp(magic, "SNGPKG", 6) != 0) return false;
  in.ignore(4 + 16);
  auto read_u64 = [&in](uint64_t& value) {
    unsigned char b[8];
    if (!in.read(reinterpret_cast<char*>(b), 8)) return false;
    value = 0;
    for (int i = 7; i >= 0; --i) value = (value << 8) | b[i];
    return true;
  };
  auto read_text = [&in](std::string& text) {
    unsigned char b[4];
    if (!in.read(reinterpret_cast<char*>(b), 4)) return false;
    uint32_t length = uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24;
    if (length > 1 << 20) return false;
    text.resize(length);
    return length == 0 || bool(in.read(text.data(), std::streamsize(length)));
  };
  uint64_t length = 0, count = 0;
  if (!read_u64(length) || !read_u64(count) || count > 4096) return true;
  for (uint64_t i = 0; i < count; ++i) {
    std::string key, value;
    if (!read_text(key) || !read_text(value)) break;
    key = Lower(key);
    value = Trim(value);
    if (key == "name" && !value.empty()) source.title = value;
    if (key == "artist") source.artist = value;
    if (key == "charter" || (key == "frets" && source.charter.empty())) source.charter = CharterName(value);
  }
  return true;
}

bool IsSng(const fs::path& path) { return Lower(Utf8Of(path.extension())) == ".sng"; }

void AddFolderSong(const fs::path& folder, std::vector<ConvertSource>& out) {
  ConvertSource source;
  source.path = folder;
  source.title = Utf8Of(folder.filename());
  ReadSongIni(folder / "song.ini", source);
  out.push_back(std::move(source));
}

void AddSng(const fs::path& file, std::vector<ConvertSource>& out) {
  ConvertSource source;
  source.path = file;
  source.sng = true;
  source.title = Utf8Of(file.stem());
  if (ReadSngHeader(file, source)) out.push_back(std::move(source));
}

#ifdef GAME_PS4_TITLE_ID
// A Rock Band 3 package (rb3con): an Xbox 360 STFS file ("CON ", "LIVE" or "PIRS"), named by its display name (UTF-16
// big-endian at 0x411, usually "Artist - Title"), else its file name.
bool ReadConHeader(const fs::path& file, ConvertSource& source) {
  std::ifstream in(file, std::ios::binary);
  char magic[4];
  if (!in.read(magic, 4)) return false;
  if (std::memcmp(magic, "CON ", 4) != 0 && std::memcmp(magic, "LIVE", 4) != 0 &&
      std::memcmp(magic, "PIRS", 4) != 0) {
    return false;
  }
  unsigned char name[0x80];
  if (in.seekg(0x411) && in.read(reinterpret_cast<char*>(name), sizeof(name))) {
    std::string text;
    for (size_t i = 0; i + 1 < sizeof(name); i += 2) {
      const unsigned code = unsigned(name[i]) << 8 | name[i + 1];
      if (code == 0) break;
      if (code < 0x80) {
        text += char(code);
      } else if (code < 0x800) {
        text += char(0xC0 | (code >> 6));
        text += char(0x80 | (code & 0x3F));
      } else {
        text += char(0xE0 | (code >> 12));
        text += char(0x80 | ((code >> 6) & 0x3F));
        text += char(0x80 | (code & 0x3F));
      }
    }
    text = Trim(text);
    if (!text.empty()) source.title = text;
  }
  return true;
}

void AddCon(const fs::path& file, std::vector<ConvertSource>& out) {
  ConvertSource source;
  source.path = file;
  source.con = true;
  source.title = Utf8Of(file.filename());
  if (ReadConHeader(file, source)) out.push_back(std::move(source));
}
#endif

void Search(const fs::path& folder, int depth, std::vector<ConvertSource>& out) {
  std::error_code ec;
  if (out.size() >= kMaxSongs) return;
  if (fs::is_regular_file(folder / "song.ini", ec)) {
    AddFolderSong(folder, out);
    return;
  }
  if (depth >= kMaxDepth) return;
  std::vector<fs::path> children;
  for (fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec), end;
       !ec && it != end; it.increment(ec)) {
    children.push_back(it->path());
  }
  std::sort(children.begin(), children.end());
  for (const fs::path& child : children) {
    if (out.size() >= kMaxSongs) return;
    std::error_code type_ec;
    if (fs::is_directory(child, type_ec)) {
      Search(child, depth + 1, out);
    } else if (IsSng(child)) {
      AddSng(child, out);
#ifdef GAME_PS4_TITLE_ID
    } else {
      AddCon(child, out);  // only when it is one
#endif
    }
  }
}

// The file name of a package: "Artist - Title_rb3con", without the characters Windows refuses in a name, and not one
// that is in the folder already (" (2)" and on).
std::string PackageName(const ConvertSource& source, const fs::path& folder) {
  std::string base;
  for (char c : source.Label()) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (u < 32 || std::strchr("<>:\"/\\|?*", c)) {
      base += '_';
    } else {
      base += c;
    }
  }
  while (!base.empty() && (base.back() == ' ' || base.back() == '.')) base.pop_back();
  // At most 120 bytes, ended at a whole UTF-8 character.
  if (base.size() > 120) base.resize(120);
  while (!base.empty() && (static_cast<unsigned char>(base.back()) & 0xC0) == 0x80) base.pop_back();
  if (!base.empty() && static_cast<unsigned char>(base.back()) >= 0xC0) base.pop_back();
  if (base.empty()) base = "song";
  std::string name = base + "_rb3con";
  std::error_code ec;
  for (int n = 2; fs::exists(folder / PathOf(name), ec) && n < 1000; ++n) {
    name = base + " (" + std::to_string(n) + ")_rb3con";
  }
  return name;
}

// song.yml with a Rock Band 3 target added (its YAML as Onyx writes it: two-space indents, "targets:" at the top
// level). Magma (Harmonix's tool, inside Onyx; on Linux through Wine) checks the chart and makes its venue when it
// can; without it Onyx makes the package all the same ("try").
// magma: Onyx's use of Magma (Harmonix's song compiler) to check the song as it builds: "try" for the Xbox 360 games;
// "false" for a PlayStation 4 game's (its package only a step to ForgeTool, built faster without it).
bool AddRb3Target(const fs::path& yaml, std::string& error, const char* magma = "try") {
  std::ifstream in(yaml, std::ios::binary);
  if (!in) {
    error = "the project has no song.yml";
    return false;
  }
  std::vector<std::string> lines;
  for (std::string line; std::getline(in, line);) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    lines.push_back(line);
  }
  in.close();
  const std::vector<std::string> target = {"  rb3:", "    game: rb3", std::string("    magma: ") + magma};
  bool done = false;
  for (size_t i = 0; i < lines.size() && !done; ++i) {
    const std::string& line = lines[i];
    if (line.rfind("targets:", 0) != 0) continue;
    const std::string rest = Trim(line.substr(8));
    if (rest.empty()) {
      // A target named rb3 already (a song made for Rock Band): left as it is.
      for (size_t k = i + 1; k < lines.size() && (lines[k].empty() || lines[k][0] == ' '); ++k) {
        if (lines[k] == "  rb3:") return true;
      }
      lines.insert(lines.begin() + ptrdiff_t(i) + 1, target.begin(), target.end());
    } else if (rest == "{}") {
      lines[i] = "targets:";
      lines.insert(lines.begin() + ptrdiff_t(i) + 1, target.begin(), target.end());
    } else {
      error = "song.yml's targets are written in a way the launcher does not read";
      return false;
    }
    done = true;
  }
  if (!done) {
    lines.push_back("targets:");
    lines.insert(lines.end(), target.begin(), target.end());
  }
  std::ofstream out(yaml, std::ios::binary | std::ios::trunc);
  for (const std::string& line : lines) out << line << '\n';
  if (!out) {
    error = "song.yml could not be written";
    return false;
  }
  return true;
}

// The rb3 target's magma (AddRb3Target's "require") set to another value; false when the song.yml has no such line.
bool SetMagma(const fs::path& yaml, const char* magma) {
  std::ifstream in(yaml, std::ios::binary);
  std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  in.close();
  const std::string line = "    magma: require";
  const size_t at = text.find(line);
  if (at == std::string::npos) return false;
  text.replace(at, line.size(), std::string("    magma: ") + magma);
  std::ofstream out(yaml, std::ios::binary | std::ios::trunc);
  return bool(out << text);
}

// Onyx's Rock Band 3 package is a "CON" of saved-game content (type 1), as Magma's are; the game reads only
// downloadable content (type 2) from the DLC folder (the SDK's content_packages.txt, as the DLC page lists them), so
// the package's header says so. Its signature is not checked by the game here (nor by Xenia).
bool MakeDownloadableContent(const fs::path& package, std::string& error) {
  std::fstream file(package, std::ios::binary | std::ios::in | std::ios::out);
  unsigned char header[0x348];
  if (!file || !file.read(reinterpret_cast<char*>(header), sizeof(header))) {
    error = "the package Onyx made could not be read";
    return false;
  }
  if (std::memcmp(header, "CON ", 4) != 0 && std::memcmp(header, "LIVE", 4) != 0 &&
      std::memcmp(header, "PIRS", 4) != 0) {
    error = "Onyx made no Xbox 360 package";
    return false;
  }
  constexpr size_t kContentType = 0x344;  // big-endian
  const uint32_t type = uint32_t(header[kContentType]) << 24 | uint32_t(header[kContentType + 1]) << 16 |
                        uint32_t(header[kContentType + 2]) << 8 | header[kContentType + 3];
  if (type == 2) return true;
  const unsigned char marketplace[4] = {0, 0, 0, 2};
  file.seekp(std::streamoff(kContentType));
  if (!file.write(reinterpret_cast<const char*>(marketplace), 4) || !file.flush()) {
    error = "the package Onyx made could not be changed";
    return false;
  }
  return true;
}

// Why Onyx failed, from its output: the lines after its last "ERROR!" up to its context (its message), else its last
// line.
std::string ErrorFromLog(const fs::path& log) {
  std::ifstream in(log, std::ios::binary);
  std::vector<std::string> lines;
  for (std::string line; std::getline(in, line);) {
    line = Trim(line);
    if (!line.empty()) lines.push_back(line);
  }
  if (lines.empty()) return "Onyx gave no message";
  size_t from = lines.size();
  for (size_t i = lines.size(); i-- > 0;) {
    if (lines[i].find("ERROR") != std::string::npos) {
      from = i + 1;
      break;
    }
  }
  std::string text;
  if (from < lines.size()) {
    // Its message ends where its context ("Context (innermost first):") or another message starts.
    for (size_t i = from; i < lines.size() && text.size() < 300; ++i) {
      if (lines[i].rfind("Context", 0) == 0 || lines[i].rfind("Warning", 0) == 0 || lines[i].rfind("ERROR", 0) == 0) {
        break;
      }
      text += (text.empty() ? "" : " ") + lines[i];
    }
  }
  // ForgeTool (.NET): "Unhandled Exception: System.SomeException: its message", then its stack ("   at ..."); the
  // newer .NET of its Linux build writes "Unhandled exception. System....".
  for (size_t i = 0; text.empty() && i < lines.size(); ++i) {
    if (lines[i].rfind("Unhandled Exception:", 0) != 0 && lines[i].rfind("Unhandled exception.", 0) != 0) continue;
    text = Trim(lines[i].substr(std::strlen("Unhandled Exception:")));
    if (const size_t colon = text.find(": "); colon != std::string::npos && text.rfind("System.", 0) == 0) {
      text = text.substr(colon + 2);  // the message, without its type
    }
  }
  if (text.empty()) {
    text = lines.back();
  }
  if (text.size() > 300) text = text.substr(0, 297) + "...";
  return text;
}

// Runs Onyx with `arguments`, its output (and errors) appended to `log`; its exit code, or -1 when it did not start
// (`error` set) or was stopped (`cancel`).
int RunOnyx(const fs::path& onyx, const std::vector<fs::path>& paths, const std::vector<std::string>& words,
            const fs::path& log, const std::atomic<bool>& cancel, std::string& error) {
  // The arguments in order: the words, with each "@N" the Nth path.
#ifdef _WIN32
  auto quote = [](const std::wstring& argument) {
    if (!argument.empty() && argument.find_first_of(L" \t\"") == std::wstring::npos) return argument;
    std::wstring out = L"\"";
    size_t backslashes = 0;
    for (wchar_t c : argument) {
      if (c == L'\\') {
        ++backslashes;
        continue;
      }
      if (c == L'"') out.append(backslashes * 2 + 1, L'\\');
      else out.append(backslashes, L'\\');
      backslashes = 0;
      out += c;
    }
    out.append(backslashes * 2, L'\\');
    return out + L"\"";
  };
  std::wstring command = quote(onyx.wstring());
  for (const std::string& word : words) {
    std::wstring argument = word.size() > 1 && word[0] == '@' ? paths[size_t(std::stoi(word.substr(1)))].wstring()
                                                               : PathOf(word).wstring();
    command += L" " + quote(argument);
  }
  SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
  HANDLE out = CreateFileW(log.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
  if (out == INVALID_HANDLE_VALUE) {
    error = "its log could not be written";
    return -1;
  }
  HANDLE null_in = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0,
                               nullptr);
  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  startup.dwFlags = STARTF_USESTDHANDLES;
  startup.hStdInput = null_in;
  startup.hStdOutput = out;
  startup.hStdError = out;
  PROCESS_INFORMATION process{};
  // In a job that ends with the launcher: Onyx and its helpers (ffmpeg, Magma) stop when it closes.
  HANDLE job = CreateJobObjectW(nullptr, nullptr);
  if (job) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
  }
  const std::wstring folder = onyx.parent_path().wstring();
  BOOL started = CreateProcessW(onyx.c_str(), command.data(), nullptr, nullptr, TRUE,
                                CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, folder.c_str(), &startup, &process);
  CloseHandle(out);
  if (null_in != INVALID_HANDLE_VALUE) CloseHandle(null_in);
  if (!started) {
    char text[64];
    std::snprintf(text, sizeof(text), "Onyx could not be started (error %lu)", GetLastError());
    error = text;
    if (job) CloseHandle(job);
    return -1;
  }
  if (job) AssignProcessToJobObject(job, process.hProcess);
  ResumeThread(process.hThread);
  CloseHandle(process.hThread);
  int code = -1;
  for (;;) {
    if (WaitForSingleObject(process.hProcess, 200) == WAIT_OBJECT_0) {
      DWORD exit_code = 1;
      GetExitCodeProcess(process.hProcess, &exit_code);
      code = int(exit_code);
      break;
    }
    if (cancel) {
      if (job) TerminateJobObject(job, 1);
      TerminateProcess(process.hProcess, 1);
      WaitForSingleObject(process.hProcess, 5000);
      break;
    }
  }
  CloseHandle(process.hProcess);
  if (job) CloseHandle(job);
  return code;
#else
  std::vector<std::string> arguments;
  for (const std::string& word : words) {
    arguments.push_back(word.size() > 1 && word[0] == '@' ? paths[size_t(std::stoi(word.substr(1)))].string() : word);
  }
  posix::Child child;
  posix::Child::Options options;
  options.folder = onyx.parent_path();
  options.capture_output = true;
  options.die_with_launcher = true;  // this thread waits for its end below
  // Onyx (a Haskell program) stops at a path or a title its locale cannot write, as any accent in the plain C locale.
  options.environment = {"LC_ALL=C.UTF-8"};
  // Onyx's own libraries, before the system's and before any Steam puts first (build_convert_tools_linux.sh).
  if (onyx.filename() == "onyx") {
    options.environment.push_back("LD_LIBRARY_PATH=" + (onyx.parent_path().parent_path() / "lib").string());
  }
  if (!child.Start(onyx, arguments, options, &error)) return -1;
  std::ofstream out(log, std::ios::binary | std::ios::app);
  char buffer[8192];
  bool stopped = false;
  for (;;) {
    long read = child.ReadOutput(buffer, sizeof(buffer), 200);
    if (read > 0) {
      out.write(buffer, read);
      continue;
    }
    if (cancel) {
      child.Kill();
      stopped = true;
      break;
    }
    if (read < 0) {
      // Its output closed: it ends.
      if (child.Wait(200)) break;
    } else if (child.Exited()) {
      // What is left in the pipe, then its end.
      while ((read = child.ReadOutput(buffer, sizeof(buffer), 0)) > 0) out.write(buffer, read);
      break;
    }
  }
  child.Wait(-1);
  return stopped ? -1 : int(child.ExitCode());
#endif
}

}  // namespace

void WriteCharter(const fs::path& addon, const std::string& charter) {
  if (charter.empty()) return;
  const fs::path file = addon / "charter.txt";
  std::string now;
  {
    std::ifstream in(file, std::ios::binary);
    std::getline(in, now);
  }
  if (now != charter) std::ofstream(file, std::ios::binary | std::ios::trunc) << charter;
}

std::vector<ConvertSource> FindConvertSources(const fs::path& path) {
  std::vector<ConvertSource> out;
  std::error_code ec;
  if (fs::is_regular_file(path, ec)) {
    if (IsSng(path)) {
      AddSng(path, out);
    } else if (Lower(Utf8Of(path.filename())) == "song.ini") {
      AddFolderSong(path.parent_path(), out);
#ifdef GAME_PS4_TITLE_ID
    } else {
      AddCon(path, out);
#endif
    }
  } else if (fs::is_directory(path, ec)) {
    Search(path, 0, out);
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const ConvertSource& a, const ConvertSource& b) { return Lower(a.Label()) < Lower(b.Label()); });
  return out;
}

#ifdef GAME_PS4_TITLE_ID
// Onyx's command line, in onyx\ next to the launcher (build_all.ps1 puts its release there): its first program named
// onyx*.exe, a folder down at most. On Linux the program of its AppImage, extracted there (build_convert_tools_linux.sh).
fs::path OnyxCommandLine(const fs::path& exe_dir) {
  std::error_code ec;
#ifndef _WIN32
  fs::path program = exe_dir / "onyx" / "usr" / "bin" / "onyx";
  return fs::is_regular_file(program, ec) ? program : fs::path();
#else
  for (fs::recursive_directory_iterator it(exe_dir / "onyx", ec), end; !ec && it != end; it.increment(ec)) {
    if (it.depth() > 1) {
      it.disable_recursion_pending();
      continue;
    }
    const std::string name = Lower(Utf8Of(it->path().filename()));
    std::error_code file_ec;
    if (name.rfind("onyx", 0) == 0 && name.size() > 4 && name.ends_with(".exe") && it->is_regular_file(file_ec)) {
      return it->path();
    }
  }
  return {};
#endif
}
#endif

fs::path OnyxProgram(const fs::path& exe_dir) {
  std::error_code ec;
#ifdef GAME_PS4_TITLE_ID
  // A PlayStation 4 game: the LibForge fork's ForgeTool (forgetool\ForgeTool.exe, a .NET Framework program; on Linux
  // forgetool/ForgeTool, the same built for .NET 8).
  {
#ifdef _WIN32
    fs::path program = exe_dir / "forgetool" / "ForgeTool.exe";
#else
    fs::path program = exe_dir / "forgetool" / "ForgeTool";
#endif
    return fs::is_regular_file(program, ec) ? program : fs::path();
  }
#endif
#ifdef _WIN32
  for (const char* name : {"onyx/onyx.exe", "onyx/onyx-cli.exe"}) {
#else
  for (const char* name : {"onyx/AppRun", "onyx/usr/bin/onyx"}) {
#endif
    fs::path program = exe_dir / PathOf(name);
    if (fs::is_regular_file(program, ec)) return program;
  }
  return {};
}

Conversion::~Conversion() {
  Cancel();
  if (thread_.joinable()) thread_.join();
}

bool Conversion::Start(const fs::path& onyx, const fs::path& work_folder, const fs::path& output_folder,
                       std::vector<ConvertSource> songs) {
  std::lock_guard lock(mutex_);
  if (progress_.state == State::kRunning || songs.empty()) return false;
  if (thread_.joinable()) thread_.join();
  progress_ = Progress{};
  progress_.state = State::kRunning;
  for (ConvertSource& source : songs) progress_.songs.push_back(Song{std::move(source)});
  cancel_ = false;
  thread_ = std::thread(&Conversion::Run, this, onyx, work_folder, output_folder);
  return true;
}

void Conversion::Cancel() { cancel_ = true; }

Conversion::Progress Conversion::Get() const {
  std::lock_guard lock(mutex_);
  return progress_;
}

void Conversion::Reset() {
  std::lock_guard lock(mutex_);
  if (progress_.state == State::kRunning) return;
  if (thread_.joinable()) thread_.join();
  progress_ = Progress{};
}

void Conversion::SetSong(size_t index, SongState state, const std::string& output, const std::string& error) {
  std::lock_guard lock(mutex_);
  progress_.current = index;
  Song& song = progress_.songs[index];
  song.state = state;
  if (!output.empty()) song.output = output;
  if (!error.empty()) song.error = error;
}

#ifdef GAME_PS4_TITLE_ID
namespace {

// ForgeTool makes nothing of some Xbox 360 songs (the older official ones, whose songs.dta has no song_id): Onyx makes
// the package anew, as gabrielofavero's con_to_rb4_pkg does (github.com/gabrielofavero/rock-band-tools).

// A project's own Rock Band 3 target built without Magma, its other settings and song ID kept; one added when it has
// none. The target's name, empty with `error` set.
std::string UseRb3Target(const fs::path& yaml, std::string& error) {
  std::vector<std::string> lines;
  {
    std::ifstream in(yaml, std::ios::binary);
    for (std::string line; std::getline(in, line);) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      lines.push_back(line);
    }
  }
  const auto targets = std::find(lines.begin(), lines.end(), "targets:");
  const auto end = std::find_if(targets == lines.end() ? targets : targets + 1, lines.end(),
                                [](const std::string& line) { return !line.empty() && line[0] != ' '; });
  for (const char* name : {"rb3", "rb3-2x"}) {
    const auto target = std::find(targets, end, "  " + std::string(name) + ":");
    if (target == end) continue;
    auto line = target + 1;
    while (line != end && line->rfind("    ", 0) == 0 && line->rfind("    magma:", 0) != 0) ++line;
    if (line != end && line->rfind("    magma:", 0) == 0) *line = "    magma: false";
    else lines.insert(target + 1, "    magma: false");
    std::ofstream out(yaml, std::ios::binary | std::ios::trunc);
    for (const std::string& each : lines) out << each << '\n';
    if (out.flush()) return name;
    error = "song.yml could not be written";
    return {};
  }
  return AddRb3Target(yaml, error, "false") ? "rb3" : "";
}

// Whether Onyx can make it anew: one song, its audio not protected. Its songs.dta's game_origin, as ForgeTool and the
// game write it, in `origin`; empty when it names none.
bool CanRebuild(const fs::path& unpacked, std::string& origin, std::string& error) {
  std::error_code ec;
  std::ifstream dta(unpacked / "songs" / "songs.dta", std::ios::binary);
  int songs = 0;
  for (fs::recursive_directory_iterator it(unpacked / "songs", ec), end; !ec && it != end; it.increment(ec)) {
    if (Lower(Utf8Of(it->path().extension())) != ".mogg") continue;
    ++songs;
    std::ifstream mogg(it->path(), std::ios::binary);
    char kind[4] = {};
    if (!mogg.read(kind, 4) || std::memcmp(kind, "\x0A\0\0\0", 4) != 0) {
      error = "its audio is protected";
      return false;
    }
  }
  if (!dta || songs != 1) {
    error = !dta || songs == 0 ? "it has no song Onyx can read" : "it has several songs; only single songs can be made anew";
    return false;
  }
  // ('game_origin' 'rb2_dlc') or (game_origin rb2_dlc); a line's comment begins with ;
  std::string text;
  for (std::string line; std::getline(dta, line);) text += line.substr(0, line.find(';')) + " ";
  static const std::regex kOrigin(R"(\(\s*'?game_origin'?\s+['"]?([A-Za-z0-9_]{1,17})['"]?\s*\))");
  if (std::smatch found; std::regex_search(text, found, kOrigin)) origin = Lower(found[1].str());
  if (origin == "rb2_dlc") origin = "rb1_dlc";  // the game has one source for both
  return true;
}

// The song's package made anew in `folder`, empty with `error` set.
fs::path RebuildPackage(const fs::path& onyx, const fs::path& source, const fs::path& folder, const fs::path& log,
                        const std::atomic<bool>& cancel, std::string& origin, std::string& error) {
  if (onyx.empty()) {
    error = "Onyx is not next to the launcher (its onyx folder)";
    return {};
  }
  std::error_code ec;
  // From a copy with a plain name (see RunForgeTool's Clone Hero songs).
  const fs::path input = folder / "input_rb3con", unpacked = folder / "unpacked", project = folder / "project";
  fs::copy_file(source, input, fs::copy_options::overwrite_existing, ec);
  if (ec) {
    error = ec.message();
    return {};
  }
  const auto run = [&](const std::vector<fs::path>& paths, const std::vector<std::string>& words) {
    if (cancel) return false;
    if (RunOnyx(onyx, paths, words, log, cancel, error) == 0) return true;
    if (error.empty()) error = ErrorFromLog(log);
    return false;
  };
  if (!run({input, unpacked}, {"extract", "@0", "--to", "@1"}) || !CanRebuild(unpacked, origin, error)) return {};
  fs::remove_all(unpacked, ec);
  if (!run({input, project}, {"import", "@0", "--to", "@1"})) return {};
  const std::string target = UseRb3Target(project / "song.yml", error);
  const fs::path package = folder / "song_rb3con";
  if (target.empty() || !run({project / "song.yml", package}, {"build", "@0", "--target", target, "--to", "@1"})) return {};
  if (!fs::is_regular_file(package, ec)) {
    error = "Onyx made no package";
    return {};
  }
  return package;
}

// The song folder ForgeTool made in `folder`: the one with sce_sys\param.sfo.
fs::path MadeSongFolder(const fs::path& folder) {
  std::error_code ec;
  for (const auto& entry : fs::directory_iterator(folder, ec)) {
    if (entry.is_directory(ec) && fs::is_regular_file(entry.path() / "sce_sys" / "param.sfo", ec)) return entry.path();
  }
  return {};
}

}  // namespace
#endif

namespace {

// The song sources of community songs ported from other games, as RB4Native.exe names them too (song_sources.cpp):
// a Rock Band 3 custom's game_origin, a Clone Hero song's source icon.
struct KnownSourceName {
  const char* code;
  const char* name;
};
constexpr KnownSourceName kKnownSources[] = {
    {"gh1", "Guitar Hero"},
    {"gh2", "Guitar Hero II"},
    {"gh2dlc", "Guitar Hero II DLC"},
    {"gh3", "Guitar Hero III"},
    {"gh3dlc", "Guitar Hero III DLC"},
    {"gh5", "Guitar Hero 5"},
    {"gh5dlc", "Guitar Hero 5 DLC"},
    {"gh80s", "Guitar Hero Encore: Rocks the 80s"},
    {"ghm", "Guitar Hero Metallica"},
    {"ghmdlc", "Guitar Hero Metallica DLC"},
    {"gha", "Guitar Hero Aerosmith"},
    {"ghsh", "Guitar Hero Smash Hits"},
    {"ghvh", "Guitar Hero Van Halen"},
    {"ghwor", "Guitar Hero Warriors of Rock"},
    {"ghwordlc", "Guitar Hero Warriors of Rock DLC"},
    {"ghwt", "Guitar Hero World Tour"},
    {"ghwtdlc", "Guitar Hero World Tour DLC"},
    {"rbvr", "Rock Band VR"},
    {"rbn", "Rock Band Network"},
    {"ugc_lost", "Lost Rock Band Releases"},
    {"bh", "Band Hero"},
    {"bh2", "Band Hero 2"},
    {"rb1_dlc", "Rock Band 1 & 2 DLC"},
    {"rb3_dlc", "Rock Band 3 DLC"},
    {"rb4_dlc", "Rock Band 4 DLC"},
    {"rb1", "Rock Band"},
    {"rb2", "Rock Band 2"},
    {"rb3", "Rock Band 3"},
    {"lego", "LEGO Rock Band"},
    {"greenday", "Green Day: Rock Band"},
    {"pg", "Power Gig: Rise of the SixString"},
    {"rr", "Rock Revolution"},
    {"st", "Stage Tour"},
    {"stdlc", "Stage Tour DLC"},
    {"djh", "DJ Hero"},
    {"fnfestival", "Fortnite Festival"},
};
// Other codes and names community songs have for them, as their letters and digits (song_sources.cpp, PortedCode).
constexpr KnownSourceName kOtherCodes[] = {
    {"gdrb", "greenday"},     {"rbgd", "greenday"},      {"greendayrb", "greenday"}, {"greendayrockba", "greenday"},
    {"rockbandgreenday", "greenday"}, {"greendayrockband", "greenday"},
    {"bandhero2", "bh2"},     {"bandheroii", "bh2"},     {"lrb", "lego"},
    {"fnf", "fnfestival"},    {"fortnitefestival", "fnfestival"},
};

std::string LowerAscii(std::string text) {
  for (char& c : text) {
    if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
  }
  return text;
}

}  // namespace

// The code of a source written another way ("gdrb": "greenday"), else as it is.
static std::string UsualCode(const std::string& written) {
  std::string letters = LowerAscii(written);
  std::erase_if(letters, [](char c) { return !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')); });
  for (const KnownSourceName& other : kOtherCodes) {
    if (letters == other.code) return other.name;
  }
  return written;
}

bool KnownSource(const std::string& typed, std::string* code, std::string* name) {
  const std::string lower = LowerAscii(UsualCode(typed));
  for (const KnownSourceName& known : kKnownSources) {
    if (lower == known.code || lower == LowerAscii(known.name) || SourceCode(typed) == known.code) {
      *code = known.code;
      *name = known.name;
      return true;
    }
  }
  return false;
}

std::string SourceCode(const std::string& name) {
  std::string code;
  for (char c : name) {
    const char lower = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    if ((lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9')) {
      code += lower;
    } else if ((c == ' ' || c == '_' || c == '-') && !code.empty() && code.back() != '_') {
      code += '_';
    }
  }
  while (!code.empty() && code.back() == '_') code.pop_back();
  if (code.size() > 17) code.resize(17);
  while (!code.empty() && code.back() == '_') code.pop_back();
  return code;
}

#ifdef GAME_PS4_TITLE_ID
namespace {

// A Clone Hero source icon's game (ForgeTool's "ch_" and the icon), as RB4Native.exe names them (song_sources.cpp).
constexpr KnownSourceName kCloneHeroIcons[] = {
    {"ch", "Clone Hero"},          {"clonehero", "Clone Hero"},   {"customs", "Customs"},
    {"custom", "Customs"},         {"gh", "Guitar Hero"},         {"ghl", "Guitar Hero Live"},
    {"rb1", "Rock Band (Clone Hero)"}, {"rb2", "Rock Band 2 (Clone Hero)"},
    {"rb3", "Rock Band 3 (Clone Hero)"}, {"rb4", "Rock Band 4 (Clone Hero)"},
    {"rbn", "Rock Band Network (Clone Hero)"}, {"tbrb", "The Beatles Rock Band"},
    {"rbb", "Rock Band Blitz"},
    {"ps", "Phase Shift"},         {"fnf", "Fortnite Festival"},  {"yarg", "YARG"}};

// The song's game_origin, from its song data (.songdta_ps4: 18 bytes at 10).
std::string SongOrigin(const fs::path& song_folder) {
  std::error_code ec;
  for (const auto& song : fs::directory_iterator(song_folder / "songs", ec)) {
    std::error_code inner_ec;
    for (const auto& file : fs::directory_iterator(song.path(), inner_ec)) {
      if (Lower(Utf8Of(file.path().extension())) != ".songdta_ps4") continue;
      std::ifstream in(file.path(), std::ios::binary);
      char origin[18] = {};
      in.seekg(10);
      if (in.read(origin, sizeof(origin))) return std::string(origin, strnlen(origin, sizeof(origin)));
    }
  }
  return {};
}

const char* KnownName(const std::string& written) {
  const std::string code = UsualCode(written);
  for (const KnownSourceName& known : kKnownSources) {
    if (code == known.code) return known.name;
  }
  return nullptr;
}

}  // namespace

std::string SourceName(const fs::path& exe_dir, const std::string& code) {
  {
    std::ifstream in(exe_dir / "rb4_sources.txt");
    std::string line;
    while (std::getline(in, line)) {
      const size_t equals = line.find('=');
      if (line.empty() || line[0] == '#' || equals == std::string::npos) continue;
      if (Trim(line.substr(0, equals)) == code) {
        const std::string name = Trim(line.substr(equals + 1));
        // Only its code as a name ("bh2 = BH2", kept from before that source had one): the source's own, as in the game.
        if (KnownName(code) && SourceCode(name) == code) break;
        if (!name.empty()) return name;
      }
    }
  }
  const bool is_code = !code.empty() && std::all_of(code.begin(), code.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  });
  if (!is_code || code == "ugc_plus" || code == "ugc") return "Customs";
  if (const char* known = KnownName(code)) return known;
  if (code.rfind("ch_", 0) == 0 && code.size() > 3) {
    const std::string icon = code.substr(3);
    if (const char* known = KnownName(icon)) return SourceName(exe_dir, icon);
    for (const KnownSourceName& ch : kCloneHeroIcons) {
      if (icon == ch.code) return ch.name;
    }
    std::string upper = icon;
    for (char& c : upper) c = char(std::toupper(static_cast<unsigned char>(c)));
    return upper;
  }
  std::string name;
  bool start = true;
  for (char c : code) {
    if (c == '_') {
      name += ' ';
      start = true;
    } else {
      name += start ? char(std::toupper(static_cast<unsigned char>(c))) : c;
      start = false;
    }
  }
  return name;
}

namespace {

// A source's name as a folder's: without the characters Windows does not allow, nor a dot or space at its end.
fs::path SourceFolderName(const std::string& name) {
  std::string out;
  for (char c : name) {
    if (static_cast<unsigned char>(c) < 32 || std::strchr("<>:\"/\\|?*", c)) continue;
    out += c;
  }
  while (!out.empty() && (out.back() == '.' || out.back() == ' ')) out.pop_back();
  if (out.empty()) out = "Customs";
  return PathOf(out);
}

}  // namespace

std::string SourceOfAddOn(const fs::path& exe_dir, const fs::path& addon) {
  std::error_code ec;
  const auto songs = std::distance(fs::directory_iterator(addon / "songs", ec), fs::directory_iterator());
  return ec || songs != 1 ? std::string() : SourceName(exe_dir, SongOrigin(addon));
}

bool SetSongDataOrigin(const fs::path& path, const std::string& origin) {
  if (origin.empty() || origin.size() > 17) return false;
  std::error_code ec;
  if (fs::file_size(path, ec) < 28 || ec) return false;
  std::fstream data(path, std::ios::in | std::ios::out | std::ios::binary);
  char field[18] = {};
  std::memcpy(field, origin.data(), origin.size());
  data.seekp(10);
  return bool(data.write(field, sizeof(field)));
}

int SetAddOnOrigin(const fs::path& addon, const std::string& origin) {
  if (origin.empty() || origin.size() > 17) return -1;
  std::error_code ec;
  // Its song data's game_origin (.songdta_ps4: 18 bytes at 10, zero-padded), as ForgeTool's --origin writes it.
  int written = 0;
  for (fs::directory_iterator song(addon / "songs", ec), end; !ec && song != end; song.increment(ec)) {
    std::error_code inner;
    for (fs::directory_iterator file(song->path(), inner), fend; !inner && file != fend; file.increment(inner)) {
      if (Lower(Utf8Of(file->path().extension())) != ".songdta_ps4") continue;
      if (!SetSongDataOrigin(file->path(), origin)) return -1;
      ++written;
    }
  }
  return written;
}

bool ChangeSongOrigin(const fs::path& exe_dir, const std::string& folder, const std::string& origin) {
  if (folder.empty() || origin.size() > 17) return false;
  const fs::path name = PathOf(folder);
  // The add-on: in the DLC folder or the disabled one, at the top or in a source's folder.
  fs::path at, top_of;
  std::error_code ec;
  for (const fs::path& top : AddOnFolders(exe_dir)) {
    if (fs::is_directory(top / name, ec)) {
      at = top / name;
    } else {
      for (fs::directory_iterator it(top, ec), end; !ec && it != end && at.empty(); it.increment(ec)) {
        std::error_code inner;
        if (fs::is_directory(it->path() / name, inner)) at = it->path() / name;
      }
    }
    if (!at.empty()) {
      top_of = top;
      break;
    }
  }
  if (at.empty()) return false;
  if (SetAddOnOrigin(at, origin) <= 0) return false;
  // Into the new source's folder (addcont\CUSA02084\<source>\<folder>), the old source's folder going when empty.
  const fs::path group = top_of / SourceFolderName(SourceName(exe_dir, origin));
  const fs::path target = group / name;
  if (target != at) {
    const fs::path old_group = at.parent_path();
    fs::create_directories(group, ec);
    fs::rename(at, target, ec);
    if (ec) {
      Log("convert: %s: source changed, but the add-on could not move (%s)", folder.c_str(), ec.message().c_str());
    } else if (old_group != top_of) {
      std::error_code empty_ec;
      if (fs::is_empty(old_group, empty_ec)) fs::remove(old_group, empty_ec);
    }
  }
  Log("convert: %s: source now %s", folder.c_str(), origin.c_str());
  return true;
}
#endif

void SaveSourceName(const fs::path& exe_dir, const std::string& code, const std::string& name) {
  const fs::path file = exe_dir / "rb4_sources.txt";
  std::vector<std::string> lines;
  {
    std::ifstream in(file, std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      const size_t equals = line.find('=');
      std::string key = equals == std::string::npos ? std::string() : line.substr(0, equals);
      while (!key.empty() && key.back() == ' ') key.pop_back();
      if (key != code) lines.push_back(line);
    }
  }
  if (lines.empty()) {
    lines.push_back("# The names of song sources of your own, for the game's song list: code = Name (the Convert tab "
                    "writes them).");
  }
  lines.push_back(code + " = " + name);
  std::ofstream out(file, std::ios::binary | std::ios::trunc);
  for (const std::string& line : lines) out << line << "\r\n";
  Log("convert: song source \"%s\" is %s (rb4_sources.txt)", name.c_str(), code.c_str());
}

#ifdef GAME_PS4_TITLE_ID
void Conversion::Run(fs::path onyx, fs::path work, fs::path output) { RunForgeTool(onyx, work, output); }

// A PlayStation 4 game: each song (a Clone Hero song or an rb3con) made into an add-on folder (sce_sys\param.sfo,
// songs\<name>\...) by ForgeTool's ch2folder or con2folder, made in <user data>\Convert and copied into the game's add-ons
// folder (addcont\<title ID>, page_convert.cpp's ConvertOutput), installed like any other add-on.
void Conversion::RunForgeTool(fs::path forgetool, fs::path work, fs::path output) {
  const auto start = std::chrono::steady_clock::now();
  const fs::path exe_dir = forgetool.parent_path().parent_path();  // (its forgetool folder is next to the launcher: OnyxProgram)
  std::error_code ec;
  fs::create_directories(output, ec);
  size_t count;
  {
    std::lock_guard lock(mutex_);
    count = progress_.songs.size();
  }
  Log("convert: %d songs with %s, into %s", int(count), Utf8Of(forgetool).c_str(), Utf8Of(output).c_str());
  // Songs converted side by side (each Onyx and ForgeTool its own process, its own work folder): a few at once, as the
  // CPU allows; each song's install into the add-ons folder one at a time.
  std::atomic<int> made{0};
  std::atomic<size_t> next{0};
  std::mutex install_mutex;
  // A drive that is full ends it, as every song after that would only fail; those not made stay for later.
  std::atomic<bool> full{false};
  auto stop_for = [&](const std::string& drive) {
    if (full.exchange(true)) return;
    Log("convert: %s is almost full: no more songs are started", drive.c_str());
    std::lock_guard lock(mutex_);
    progress_.full_drive = drive;
  };
  auto failed = [&](size_t i, const fs::path& folder, const std::string& error) {
    if (const std::string drive = FullDrive({work, output}, kRoomLeft); !drive.empty()) {
      stop_for(drive);
      SetSong(i, SongState::kSkipped);
    } else {
      SetSong(i, SongState::kFailed, {}, error);
    }
    KeepLogsOnly(folder);
  };
  fs::create_directories(work, ec);
  ClearEarlierWork(work);
  auto convert_one = [&](size_t i) {
    std::error_code ec;
    ConvertSource source;
    {
      std::lock_guard lock(mutex_);
      source = progress_.songs[i].source;
    }
    if (!cancel_ && !full) {
      if (const std::string drive = FullDrive({work, output}, kRoomToStart); !drive.empty()) stop_for(drive);
    }
    if (cancel_ || full) {
      SetSong(i, SongState::kSkipped);
      return;
    }
    const auto song_start = std::chrono::steady_clock::now();
    const fs::path folder = work / std::to_string(i);
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);
    const fs::path log = folder / "forgetool.log";
    const fs::path made_in = folder / "out";
    fs::create_directories(made_in, ec);
    {
      std::lock_guard lock(mutex_);
      progress_.log = log;
    }
    std::string error;
    int code = 0;
    // A Clone Hero song: made into a Rock Band 3 package by Onyx first (its import, then its rb3 build: its audio
    // encoded, its venue and lip-sync made by Onyx), and that package into the add-on as any rb3con.
    fs::path package = source.path;
    if (!source.con) {
      const fs::path onyx = OnyxCommandLine(exe_dir);
      const fs::path onyx_log = folder / "onyx.log";
      const fs::path project = folder / "project";
      {
        std::lock_guard lock(mutex_);
        progress_.log = onyx_log;
      }
      if (onyx.empty()) {
        code = 1;
        error = "Onyx is not next to the launcher (its onyx folder)";
      }
      // Onyx (a Haskell program) prints the song's path through its console's code page and stops at a character
      // outside it ("Pink Floyd - Brain Damage／Eclipse": commitBuffer: invalid argument): such a song is read from a
      // copy under a plain name in its work folder.
      fs::path input = source.path;
      const std::string path_text = Utf8Of(source.path);
      if (std::any_of(path_text.begin(), path_text.end(), [](char c) { return static_cast<unsigned char>(c) >= 0x80; })) {
        fs::path copy = folder / "song";
        if (!fs::is_directory(source.path, ec)) copy += source.path.extension();
        fs::copy(source.path, copy, fs::copy_options::recursive, ec);
        if (!ec) input = copy;
      }
      if (code == 0) {
        SetSong(i, SongState::kImporting);
        code = RunOnyx(onyx, {input, project}, {"import", "@0", "--to", "@1"}, onyx_log, cancel_, error);
        if (code == 0 && !fs::is_regular_file(project / "song.yml", ec)) {
          code = 1;
          error = "Onyx made no project of it";
        }
#ifdef _WIN32
        if (code == 0 && !AddRb3Target(project / "song.yml", error, "require")) code = 1;
#else
        // Without Magma, a Windows program: the song's venue is the launcher's (venue.h). A song whose MIDI file that
        // does not read is made all the same, its stage dark.
        if (code == 0 && !AddRb3Target(project / "song.yml", error, "false")) code = 1;
        std::string venue_error;
        if (code == 0 && !AddVenueToFile(project / "notes.mid", venue_error)) {
          Log("convert: %s: no venue made: %s", source.Label().c_str(), venue_error.c_str());
        }
#endif
        if (code == 0) {
          if (const size_t notes = FixFiveLaneDrums(source.path, project / "notes.mid")) {
            Log("convert: %s: %d five-lane drum notes put in their lanes", source.Label().c_str(), int(notes));
          } else if (const size_t more = MakeFiveLaneProject(source.path, project)) {
            Log("convert: %s: a Guitar Hero song's drums: five lanes, %d notes are cymbals", source.Label().c_str(), int(more));
          }
          if (const size_t fills = AddDrumFills(project / "notes.mid")) {
            Log("convert: %s: no drum fills to start Overdrive with: %d added", source.Label().c_str(), int(fills));
          }
          if (MakeCrashesGreen(project)) Log("convert: %s: its orange cymbals are green, not blue", source.Label().c_str());
        }
      }
      package = folder / "song_rb3con";
      if (code == 0 && !cancel_) {
        SetSong(i, SongState::kBuilding);
        auto build = [&] {
          int built = RunOnyx(onyx, {project / "song.yml", package}, {"build", "@0", "--target", "rb3", "--to", "@1"},
                              onyx_log, cancel_, error);
          if (built == 0 && !fs::is_regular_file(package, ec)) {
            built = 1;
            error = "Onyx made no package";
          }
          return built;
        };
        // Magma (Harmonix's song compiler) checks the song as Onyx builds it; a song it fails is built again with
        // Magma optional (magma: try), Onyx making what Magma would not.
        code = build();
        if (code != 0 && !cancel_ && SetMagma(project / "song.yml", "try")) {
          Log("convert: %s: Onyx failed with Magma (%s); again with Magma optional", source.Label().c_str(),
              (error.empty() ? ErrorFromLog(onyx_log) : error).c_str());
          error.clear();
          code = build();
        }
      }
      if (code != 0 && !cancel_) {
        if (error.empty()) error = ErrorFromLog(onyx_log);
        Log("convert: %s: Onyx failed (%d): %s (its output: %s)", source.Label().c_str(), code, error.c_str(),
            Utf8Of(onyx_log).c_str());
        failed(i, folder, error);
        return;
      }
      std::lock_guard lock(mutex_);
      progress_.log = log;
    }
    SetSong(i, SongState::kBuilding);
    // con2folder: the folder named by the 16 characters of its content ID's end (CHHOLLYWOODU0494, as official
    // add-ons' folders are), not the whole content ID (UP8802-CUSA02084_00-CHHOLLYWOODU0494).
    // The source chosen on the Convert tab, for every song (else each song's own).
    std::vector<std::string> words = {"con2folder", "--16-char-id"};
    const std::string& origin = source.origin.empty() ? origin_ : source.origin;
    if (!origin.empty()) {
      words.push_back("--origin");
      words.push_back(origin);
    }
    std::vector<fs::path> paths = {package, made_in};
    words.push_back("@0");
    words.push_back("@1");
    if (code == 0 && !cancel_) code = RunOnyx(forgetool, paths, words, log, cancel_, error);
    fs::path song = code == 0 ? MadeSongFolder(made_in) : fs::path();
    if (code == 0 && song.empty()) {
      code = 1;
      error = "ForgeTool made no song folder";
    }
    bool rebuilt = false;
    // (-1: ForgeTool did not start, which another package does not change.)
    if (source.con && code != 0 && code != -1 && !cancel_) {
      const std::string first = error.empty() ? ErrorFromLog(log) : error;
      Log("convert: %s: ForgeTool failed (%d): %s; Onyx makes its package anew", source.Label().c_str(), code, first.c_str());
      SetSong(i, SongState::kImporting);
      const fs::path onyx_log = folder / "onyx.log", again_log = folder / "forgetool_again.log", again = folder / "again";
      std::string why, own_origin;
      package = RebuildPackage(OnyxCommandLine(exe_dir), source.path, folder, onyx_log, cancel_,
                               own_origin, why);
      if (!package.empty() && !cancel_) {
        SetSong(i, SongState::kBuilding);
        fs::create_directories(again, ec);
        words = {"con2folder", "--16-char-id"};
        if (const std::string& given = origin.empty() ? own_origin : origin; !given.empty()) {
          words.push_back("--origin");
          words.push_back(given);
        }
        words.push_back("@0");
        words.push_back("@1");
        code = RunOnyx(forgetool, {package, again}, words, again_log, cancel_, why);
        song = code == 0 ? MadeSongFolder(again) : fs::path();
        if (code != 0 && why.empty()) why = ErrorFromLog(again_log);
        if (code == 0 && song.empty()) {
          code = 1;
          why = "ForgeTool made no song folder of it";
        }
      }
      rebuilt = code == 0;
      // Its ID comes from its name, which Onyx may have changed: never over a song that is there, but its own earlier one.
      if (rebuilt && Utf8Of(song.filename()) != source.replaces && !FindAddOnAnywhere(exe_dir, song.filename()).empty()) {
        code = 1;
        why = "a song with its ID (" + Utf8Of(song.filename()) + ") is in the add-ons already, and stays";
      }
      error = code == 0 ? std::string() : first + ". Rebuilding it with Onyx: " + why;
    }
    if (cancel_) {
      Log("convert: %s: stopped", source.Label().c_str());
      SetSong(i, SongState::kSkipped);
      fs::remove_all(folder, ec);
      return;
    }
    if (code != 0) {
      if (error.empty()) error = ErrorFromLog(log);
      Log("convert: %s: failed (%d): %s (ForgeTool's output: %s)", source.Label().c_str(), code, error.c_str(),
          Utf8Of(log).c_str());
      failed(i, folder, error);
      return;
    }
    if (!source.con) KeepExpertPlusChart(source.path, song);
    if (const int keys = AddKeysCharts(package, song, folder, [&](const fs::path& midi, const fs::path& chart) {
          std::string why;
          return !cancel_ && RunOnyx(forgetool, {midi, chart}, {"mid2rbmid", "@0", "@1"}, folder / "keys.log", cancel_, why) == 0 &&
                 fs::is_regular_file(chart, ec);
        })) {
      Log("convert: %s: %d with keys", source.Label().c_str(), keys);
    }
    WriteCharter(song, source.charter);
    std::lock_guard install(install_mutex);  // one song at a time into the add-ons folder
    // Copied as <name>.part first, so that the DLC page never reads a song half written; a song converted again
    // replaces its earlier folder, wherever it was. Each song goes in its source's folder (addcont\CUSA02084\Hazbin
    // Hotel\ROBHAZBS2BAD3660), named as the game names the source; the game reads add-ons one folder down.
    const std::string name = Utf8Of(song.filename());
    fs::path target = output / SourceFolderName(SourceName(exe_dir, SongOrigin(song))) / song.filename();
    // In the player's own folder one that is there is replaced where it is: how that folder is ordered is theirs.
    const bool own = output != DlcFolder(exe_dir);
    if (own) {
      if (const fs::path there = FindAddOn(output, song.filename()); !there.empty()) target = there;
    }
    const fs::path group = target.parent_path();
    for (const fs::path& top : {DlcFolder(exe_dir), DisabledDlcFolder(exe_dir)}) {
      std::error_code old_ec;
      if (top / song.filename() != target) fs::remove_all(top / song.filename(), old_ec);
      for (const auto& other : fs::directory_iterator(top, old_ec)) {
        std::error_code inner_ec;
        const fs::path earlier = other.path() / song.filename();
        if (earlier != target && other.is_directory(inner_ec) &&
            !fs::exists(other.path() / "sce_sys" / "param.sfo", inner_ec) && fs::is_directory(earlier, inner_ec)) {
          fs::remove_all(earlier, inner_ec);
          if (fs::is_empty(other.path(), inner_ec)) fs::remove(other.path(), inner_ec);
        }
      }
    }
    fs::create_directories(group, ec);
    fs::path part = target;
    part += ".part";
    fs::remove_all(part, ec);
    fs::copy(song, part, fs::copy_options::recursive, ec);
    if (!ec) MoveIntoPlace(part, target, cancel_, ec);
    if (ec) {
      std::error_code ignored;
      fs::remove_all(part, ignored);
      Log("convert: %s: the song could not be written to %s: %s", source.Label().c_str(), Utf8Of(target).c_str(),
          ec.message().c_str());
      failed(i, folder, "it could not be written to the add-ons folder: " + ec.message());
      return;
    }
    fs::remove_all(folder, ec);
    ++made;
    Log("convert: %s -> %s in %.1f s", source.Label().c_str(), name.c_str(),
        std::chrono::duration<double>(std::chrono::steady_clock::now() - song_start).count());
    SetSong(i, SongState::kDone, name);
    if (rebuilt) {
      std::lock_guard lock(mutex_);
      progress_.songs[i].rebuilt = true;
    }
  };
  const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
  const size_t workers = std::min<size_t>(count, std::clamp(cores / 2, 1u, 6u));
  Log("convert: %d at once", int(workers));
  std::vector<std::thread> threads;
  for (size_t w = 0; w < workers; ++w) {
    threads.emplace_back([&] {
      for (size_t i; (i = next++) < count;) convert_one(i);
    });
  }
  for (std::thread& thread : threads) thread.join();
  // A work folder that something held open when its song was done. (Only this thread changes the songs now.)
  for (size_t i = 0; i < count; ++i) {
    if (progress_.songs[i].state == SongState::kDone) fs::remove_all(work / std::to_string(i), ec);
  }
  std::lock_guard lock(mutex_);
  progress_.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  progress_.state = cancel_ || full ? State::kCancelled : State::kDone;
  Log("convert: %d of %d made in %.1f s%s", made.load(), int(count), progress_.seconds, full ? " (the drive is full)" : cancel_ ? " (stopped)" : "");
}

// Onyx's conversion (below) is the Xbox 360 games'; kept compiled for them.
void Conversion::RunOnyxSongs(fs::path onyx, fs::path work, fs::path output) {
#else
void Conversion::Run(fs::path onyx, fs::path work, fs::path output) {
#endif
  const auto start = std::chrono::steady_clock::now();
  std::error_code ec;
  fs::create_directories(output, ec);
  size_t count;
  {
    std::lock_guard lock(mutex_);
    count = progress_.songs.size();
  }
  Log("convert: %d songs with %s, into %s", int(count), Utf8Of(onyx).c_str(), Utf8Of(output).c_str());
  int made = 0;
  for (size_t i = 0; i < count; ++i) {
    ConvertSource source;
    {
      std::lock_guard lock(mutex_);
      source = progress_.songs[i].source;
    }
    if (cancel_) {
      SetSong(i, SongState::kSkipped);
      continue;
    }
    const auto song_start = std::chrono::steady_clock::now();
    // A folder of its own for the song's project, emptied first (one left by a conversion stopped).
    const fs::path folder = work / std::to_string(i);
    fs::remove_all(folder, ec);
    fs::create_directories(folder, ec);
    const fs::path log = folder / "onyx.log";
    const fs::path project = folder / "project";
    {
      std::lock_guard lock(mutex_);
      progress_.log = log;
    }
    std::string error;
    SetSong(i, SongState::kImporting);
    int code = RunOnyx(onyx, {source.path, project}, {"import", "@0", "--to", "@1"}, log, cancel_, error);
    if (code == 0 && !fs::is_regular_file(project / "song.yml", ec)) {
      code = 1;
      error = "Onyx made no project of it";
    }
    if (code == 0 && !AddRb3Target(project / "song.yml", error)) code = 1;
    const fs::path built = folder / "song_rb3con";
    if (code == 0 && !cancel_) {
      SetSong(i, SongState::kBuilding);
      code = RunOnyx(onyx, {project / "song.yml", built}, {"build", "@0", "--target", "rb3", "--to", "@1"}, log,
                     cancel_, error);
      if (code == 0 && !fs::is_regular_file(built, ec)) {
        code = 1;
        error = "Onyx made no package";
      }
      if (code == 0 && !MakeDownloadableContent(built, error)) code = 1;
    }
    if (cancel_) {
      Log("convert: %s: stopped", source.Label().c_str());
      SetSong(i, SongState::kSkipped);
      fs::remove_all(folder, ec);
      continue;
    }
    if (code != 0) {
      if (error.empty()) error = ErrorFromLog(log);
      Log("convert: %s: failed (%d): %s (Onyx's output: %s)", source.Label().c_str(), code, error.c_str(),
          Utf8Of(log).c_str());
      SetSong(i, SongState::kFailed, {}, error);
      // Its project and log kept for a look (the next conversion empties the folder).
      continue;
    }
    // Into the DLC folder's RB3-Blitz Conversions: copied (the user data and the DLC folder may be on different drives), as a
    // .part first so that the DLC page never reads a package half written.
    const std::string name = PackageName(source, output);
    const fs::path target = output / PathOf(name);
    fs::path part = target;
    part += ".part";
    fs::copy_file(built, part, fs::copy_options::overwrite_existing, ec);
    if (!ec) fs::rename(part, target, ec);
    if (ec) {
      fs::remove(part, ec);
      Log("convert: %s: the package could not be written to %s: %s", source.Label().c_str(), Utf8Of(target).c_str(),
          ec.message().c_str());
      SetSong(i, SongState::kFailed, {}, "it could not be written to the RB3-Blitz Conversions folder: " + ec.message());
      continue;
    }
    fs::remove_all(folder, ec);
    ++made;
    Log("convert: %s -> %s in %.1f s", source.Label().c_str(), name.c_str(),
        std::chrono::duration<double>(std::chrono::steady_clock::now() - song_start).count());
    SetSong(i, SongState::kDone, name);
  }
  std::lock_guard lock(mutex_);
  progress_.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  progress_.state = cancel_ ? State::kCancelled : State::kDone;
  Log("convert: %d of %d made in %.1f s%s", made, int(count), progress_.seconds, cancel_ ? " (stopped)" : "");
}

}  // namespace launcher
