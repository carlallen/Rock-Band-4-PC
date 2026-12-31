// The launcher's own file and folder dialog (file_picker.h), made for a controller: a list of places (the player's
// folders, the drives and SD cards), then of what a folder holds. A opens a folder or chooses a file, B goes back up,
// X takes the folder shown (or the files marked), LB and RB move ten rows, View shows the hidden ones.

#ifdef _WIN32
#include <windows.h>
#include <knownfolders.h>
#include <objbase.h>
#include <shlobj.h>
#else
#include <mntent.h>
#endif

#include "file_picker.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "app.h"
#include "ui/board.h"
#include "launcher_log.h"
#ifndef _WIN32
#include "posix.h"
#endif
#include "texts.h"

namespace launcher {

using namespace ui;

namespace {

namespace fs = std::filesystem;

// A path as SDL's dialogs give it; what is not valid text is replaced, not thrown at.
std::string Utf8(const fs::path& path) {
#ifdef _WIN32
  const std::wstring& wide = path.native();
  if (wide.empty()) return {};
  const int length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), int(wide.size()), nullptr, 0, nullptr, nullptr);
  std::string text(size_t(std::max(length, 0)), '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide.data(), int(wide.size()), text.data(), length, nullptr, nullptr);
  return text;
#else
  return path.native();
#endif
}

fs::path FromUtf8(const std::string& text) {
  return fs::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

// Steam sets SteamDeck=1 on the Steam Deck and SteamGamepadUI=1 in Big Picture and Game Mode (Proton passes both on);
// gamescope, Game Mode's compositor, names its display.
bool SteamGameMode() {
  auto is_one = [](const char* name) {
    const char* value = SDL_getenv(name);
    return value && std::string_view(value) == "1";
  };
  const char* gamescope = SDL_getenv("GAMESCOPE_WAYLAND_DISPLAY");
  return is_one("SteamDeck") || is_one("SteamGamepadUI") || (gamescope && *gamescope);
}

struct Request {
  SDL_DialogFileCallback callback = nullptr;
  void* userdata = nullptr;
  const SDL_DialogFileFilter* filters = nullptr;
  int filter_count = 0;
  std::string start;
  bool folder = false;
  bool many = false;
};

struct Entry {
  std::string name;
  std::string detail;  // at the row's right: a file's size, a place's path
  fs::path path;
  Icon icon = Icon::kFolder;
  bool folder = true;
};

struct Listing {
  std::vector<Entry> entries;
  size_t other_files = 0;  // not shown: of another kind, or files where a folder is asked for
  bool failed = false;     // it cannot be read
};

// A folder being read, on a thread of its own: a sleeping drive or a network one takes its time.
struct Reading {
  std::mutex mutex;
  std::optional<Listing> done;
};

// Asked for and not shown yet: from the main thread, or from SDL's when the desktop has no dialog.
std::mutex g_asked_mutex;
std::optional<Request> g_asked;
std::atomic<bool> g_waiting = false;
bool g_controller = false;  // the player's last input was a controller's

struct Picker {
  bool open = false;
  bool opened = false;  // drawn once: its popup is open
  Request request;
  fs::path folder;  // empty: the places
  fs::path place;   // the place `folder` was reached from: B goes back to the places from it
  std::shared_ptr<Reading> reading;
  uint64_t reading_since = 0;
  Listing listing;
  std::set<std::string> marked;
  fs::path focus;          // the row to give the focus to once the folder is read
  bool focus_wanted = false;
  bool focus_shown = false;
  int generation = 0;  // of the listing: its rows' ids
  bool hidden = false;
};
Picker g_picker;
fs::path g_last_folder;  // where the last one was left

// What `callback` gets: the paths, or none when it was cancelled.
void Answer(const Request& request, const std::vector<std::string>& paths) {
  std::vector<const char*> list;
  for (const std::string& path : paths) list.push_back(path.c_str());
  list.push_back(nullptr);
  request.callback(request.userdata, list.data(), -1);
}

// The main loop sleeps while nothing happens: an event wakes it.
void Wake() {
  SDL_Event event = {};
  event.type = SDL_EVENT_USER;
  SDL_PushEvent(&event);
}

void Ask(Request request) {
  std::optional<Request> before;
  {
    std::lock_guard lock(g_asked_mutex);
    before = std::move(g_asked);
    g_asked = std::move(request);
    g_waiting = true;
  }
  if (before) Answer(*before, {});
  Wake();
}

void Show(Request request, SDL_Window* window) {
  if (g_controller || AnyGamepadButtonDown() || SteamGameMode()) {
    Ask(std::move(request));
    return;
  }
  // SDL answers without a list when it could show no dialog (on Linux: no desktop portal, no zenity).
  auto answer = [](void* userdata, const char* const* files, int filter) {
    std::unique_ptr<Request> asked(static_cast<Request*>(userdata));
    if (files) {
      asked->callback(asked->userdata, files, filter);
    } else {
      Log("the system's file dialog: %s; the launcher's own instead", SDL_GetError());
      Ask(std::move(*asked));
    }
  };
  auto* held = new Request(std::move(request));
  const char* start = held->start.empty() ? nullptr : held->start.c_str();
  if (held->folder) {
    SDL_ShowOpenFolderDialog(answer, held, window, start, held->many);
  } else {
    SDL_ShowOpenFileDialog(answer, held, window, held->filters, held->filter_count, start, held->many);
  }
}

std::string Lower(std::string text) {
  for (char& c : text) {
    if (c >= 'A' && c <= 'Z') c = char(c + 32);
  }
  return text;
}

// Whether a file's name fits one of the filters ("pkg;bin", "*").
bool Fits(const Request& request, const std::string& name) {
  if (request.filter_count <= 0) return true;
  const std::string lower = Lower(name);
  for (int i = 0; i < request.filter_count; ++i) {
    const std::string pattern = Lower(request.filters[i].pattern);
    for (size_t start = 0; start <= pattern.size();) {
      const size_t end = std::min(pattern.find(';', start), pattern.size());
      const std::string extension = pattern.substr(start, end - start);
      if (extension == "*" || (!extension.empty() && lower.ends_with("." + extension))) return true;
      start = end + 1;
    }
  }
  return false;
}

std::string SizeText(uint64_t bytes) {
  char text[32];
  const double mb = double(bytes) / (1024.0 * 1024.0);
  if (mb >= 1024.0) {
    std::snprintf(text, sizeof(text), "%.1f GB", mb / 1024.0);
  } else if (mb >= 1.0) {
    std::snprintf(text, sizeof(text), "%.0f MB", mb);
  } else {
    std::snprintf(text, sizeof(text), "%.0f KB", std::max(1.0, double(bytes) / 1024.0));
  }
  return text;
}

#ifdef _WIN32

// An environment variable of Windows' (not SDL's nor the C library's, whose copies may miss Wine's own).
std::wstring Environment(const wchar_t* name) {
  wchar_t value[1024];
  const DWORD length = GetEnvironmentVariableW(name, value, DWORD(std::size(value)));
  return length < std::size(value) ? std::wstring(value, length) : std::wstring();
}

// Under Wine and Proton: the player's folder on Linux as drive Z: has it, empty on Windows. The user folders Windows
// has there are the prefix's, where nobody keeps files.
fs::path LinuxHome() {
  const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
  if (!ntdll || !GetProcAddress(ntdll, "wine_get_version")) return {};
  std::error_code ec;
  // Wine's: "\\??\\Z:\\home\\deck", or "\\??\\unix\\home\\deck".
  std::wstring home = Environment(L"WINEHOMEDIR");
  if (home.starts_with(L"\\??\\")) home.erase(0, 4);
  if (home.starts_with(L"unix\\")) home.replace(0, 4, L"Z:");
  if (!home.empty() && fs::is_directory(home, ec)) return home;
  // Proton's: Steam's folder, in the player's.
  std::wstring steam = Environment(L"STEAM_COMPAT_CLIENT_INSTALL_PATH");
  std::replace(steam.begin(), steam.end(), L'/', L'\\');
  for (const wchar_t* inside : {L"\\.local\\share\\Steam", L"\\.steam\\", L"\\.var\\app\\"}) {
    if (const size_t at = steam.find(inside); at != std::wstring::npos) {
      const fs::path path = L"Z:" + steam.substr(0, at);
      if (fs::is_directory(path, ec)) return path;
    }
  }
  return {};
}

fs::path KnownFolder(const KNOWNFOLDERID& id) {
  PWSTR path = nullptr;
  fs::path folder;
  if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &path)) && path) folder = path;
  CoTaskMemFree(path);
  return folder;
}

#endif

Listing Places(const fs::path& game_folder, const Texts& t) {
  Listing places;
  auto add = [&](std::string name, const fs::path& path, Icon icon) {
    std::error_code ec;
    if (path.empty() || !fs::is_directory(path, ec)) return;
    for (const Entry& e : places.entries) {
      if (e.path == path) return;
    }
    places.entries.push_back({std::move(name), Utf8(path), path, icon, true});
  };
  auto add_home = [&](const fs::path& home) {
    if (home.empty()) return;
    add(t.picker_home, home, Icon::kFolder);
    add(t.picker_downloads, home / "Downloads", Icon::kDownload);
    add(t.picker_documents, home / "Documents", Icon::kFolder);
    add(t.picker_desktop, home / "Desktop", Icon::kMonitor);
  };
#ifdef _WIN32
  const fs::path linux_home = LinuxHome();
  if (!linux_home.empty()) {
    add_home(linux_home);
  } else {
    // Asked of Windows: OneDrive or the player may have moved them.
    add(t.picker_home, KnownFolder(FOLDERID_Profile), Icon::kFolder);
    add(t.picker_downloads, KnownFolder(FOLDERID_Downloads), Icon::kDownload);
    add(t.picker_documents, KnownFolder(FOLDERID_Documents), Icon::kFolder);
    add(t.picker_desktop, KnownFolder(FOLDERID_Desktop), Icon::kMonitor);
  }
  add(t.picker_game_folder, game_folder, Icon::kGamepad);
  if (!linux_home.empty()) {
    // The SD card and the other drives where SteamOS and desktops mount them: /run/media/<name>, or in the user's
    // folder there.
    std::error_code ec;
    auto folders = [&](const fs::path& in) {
      std::vector<fs::path> found;
      for (fs::directory_iterator it(in, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code failed;
        if (it->is_directory(failed)) found.push_back(it->path());
      }
      return found;
    };
    for (const fs::path& mounts : {fs::path(L"Z:\\run\\media"), fs::path(L"Z:\\media")}) {
      for (const fs::path& in : folders(mounts)) {
        if (in.filename().wstring().starts_with(L"mmcblk")) {
          add(std::string(t.picker_sd_card) + " (" + Utf8(in.filename()) + ")", in, Icon::kDrive);
          continue;
        }
        for (const fs::path& drive : folders(in)) add(Utf8(drive.filename()), drive, Icon::kDrive);
      }
    }
    for (const fs::path& drive : folders(L"Z:\\mnt")) add(Utf8(drive.filename()), drive, Icon::kDrive);
    add(t.picker_file_system, L"Z:\\", Icon::kDrive);
  }
  // The drives, those of the network too; no question about an empty card reader.
  DWORD mode = 0;
  SetThreadErrorMode(SEM_FAILCRITICALERRORS, &mode);
  const DWORD drives = GetLogicalDrives();
  for (int i = 0; i < 26; ++i) {
    if (!(drives & (1u << i))) continue;
    const wchar_t root[] = {wchar_t(L'A' + i), L':', L'\\', 0};
    wchar_t label[MAX_PATH + 1] = L"";
    GetVolumeInformationW(root, label, MAX_PATH, nullptr, nullptr, nullptr, nullptr, 0);
    const std::string letter = Utf8(fs::path(std::wstring(root, 2)));
    add(label[0] ? Utf8(fs::path(label)) + " (" + letter + ")" : letter, root, Icon::kDrive);
  }
  SetThreadErrorMode(mode, nullptr);
#else
  add_home(posix::HomeFolder());
  add(t.picker_game_folder, game_folder, Icon::kGamepad);
  // The SD card and the other drives: where desktops and SteamOS mount them.
  if (FILE* mounts = setmntent("/proc/self/mounts", "r")) {
    while (const mntent* mount = getmntent(mounts)) {
      const std::string at = mount->mnt_dir;
      if (!at.starts_with("/run/media/") && !at.starts_with("/media/") && !at.starts_with("/mnt/")) continue;
      const bool card = std::string_view(mount->mnt_fsname).starts_with("/dev/mmcblk");
      const std::string name = Utf8(fs::path(at).filename());
      add(card ? std::string(t.picker_sd_card) + " (" + name + ")" : name, at, Icon::kDrive);
    }
    endmntent(mounts);
  }
  add(t.picker_file_system, "/", Icon::kDrive);
#endif
  return places;
}

bool Hidden(const fs::directory_entry& entry, const std::string& name) {
#ifdef _WIN32
  const DWORD attributes = GetFileAttributesW(entry.path().c_str());
  if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))) return true;
#else
  (void)entry;
#endif
  return name.starts_with(".");
}

// By name, the numbers in it by their value ("Pack 9" before "Pack 10").
bool Before(const std::string& a, const std::string& b) {
  auto digit = [](char c) { return c >= '0' && c <= '9'; };
  size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    if (digit(a[i]) && digit(b[j])) {
      while (i < a.size() && a[i] == '0') ++i;
      while (j < b.size() && b[j] == '0') ++j;
      size_t end_a = i, end_b = j;
      while (end_a < a.size() && digit(a[end_a])) ++end_a;
      while (end_b < b.size() && digit(b[end_b])) ++end_b;
      if (end_a - i != end_b - j) return end_a - i < end_b - j;
      if (const int by = a.compare(i, end_a - i, b, j, end_b - j)) return by < 0;
      i = end_a;
      j = end_b;
    } else if (a[i] != b[j]) {
      return uint8_t(a[i]) < uint8_t(b[j]);
    } else {
      ++i;
      ++j;
    }
  }
  return a.size() - i < b.size() - j;
}

Listing ReadFolder(const fs::path& folder, const Request& request, bool hidden) {
  Listing listing;
  std::error_code ec;
  fs::directory_iterator it(folder, ec);
  if (ec) {
    Log("file picker: %s: error %d", Utf8(folder).c_str(), ec.value());
    listing.failed = true;
    return listing;
  }
  for (const fs::directory_iterator end; it != end;) {
    const std::string name = Utf8(it->path().filename());
    if (hidden || !Hidden(*it, name)) {
      std::error_code failed;
      if (it->is_directory(failed)) {
        listing.entries.push_back({name, "", it->path(), Icon::kFolder, true});
      } else if (it->is_regular_file(failed)) {
        if (request.folder || !Fits(request, name)) {
          ++listing.other_files;
        } else {
          const uint64_t size = it->file_size(failed);
          listing.entries.push_back({name, failed ? "" : SizeText(size), it->path(), Icon::kPackage, false});
        }
      }
    }
    it.increment(ec);
    if (ec) {
      Log("file picker: %s, read in part: error %d", Utf8(folder).c_str(), ec.value());
      break;
    }
  }
  // Folders first; the numbers in the names by their value.
  std::vector<std::pair<std::string, size_t>> order;
  for (size_t i = 0; i < listing.entries.size(); ++i) order.emplace_back(Lower(listing.entries[i].name), i);
  std::stable_sort(order.begin(), order.end(), [&](const auto& a, const auto& b) {
    const bool folder_a = listing.entries[a.second].folder, folder_b = listing.entries[b.second].folder;
    if (folder_a != folder_b) return folder_a;
    return Before(a.first, b.first);
  });
  std::vector<Entry> sorted;
  for (const auto& [name, index] : order) sorted.push_back(std::move(listing.entries[index]));
  listing.entries = std::move(sorted);
  return listing;
}

// Shows `folder` (empty: the places), the focus on the row of `focus`, else on the first.
void Go(const fs::path& folder, fs::path focus, const fs::path& game_folder, const Texts& texts) {
  Picker& p = g_picker;
  p.folder = folder;
  p.focus = std::move(focus);
  p.focus_wanted = true;
  p.listing = {};
  ++p.generation;
  // On a thread of its own, let go when another folder is opened before it ends.
  auto reading = std::make_shared<Reading>();
  p.reading = reading;
  p.reading_since = SDL_GetTicks();
  std::thread([reading, folder, game_folder, request = p.request, hidden = p.hidden, texts] {
    Listing listing = folder.empty() ? Places(game_folder, texts) : ReadFolder(folder, request, hidden);
    {
      std::lock_guard lock(reading->mutex);
      reading->done = std::move(listing);
    }
    Wake();
  }).detach();
}

// The path cut at its start to fit: its last folders say where it is.
std::string EllipsizeStart(const Type& type, const std::string& text, float width) {
  if (MeasureText(type, text).x <= width) return text;
  for (size_t at = 1; at < text.size(); ++at) {
    if ((uint8_t(text[at]) & 0xC0) == 0x80) continue;  // inside a character
    const std::string cut = "\xE2\x80\xA6" + text.substr(at);
    if (MeasureText(type, cut).x <= width) return cut;
  }
  return "\xE2\x80\xA6";
}

}  // namespace

void ShowOpenFolderDialog(SDL_DialogFileCallback callback, void* userdata, SDL_Window* window, const char* folder,
                          bool many) {
  Show({callback, userdata, nullptr, 0, folder ? folder : "", true, many}, window);
}

void ShowOpenFileDialog(SDL_DialogFileCallback callback, void* userdata, SDL_Window* window,
                        const SDL_DialogFileFilter* filters, int count, const char* folder, bool many) {
  Show({callback, userdata, filters, count, folder ? folder : "", false, many}, window);
}

void SetFilePickerController(bool used) { g_controller = used; }

bool FilePickerOpen() { return g_picker.open || g_waiting; }

void App::FilePickerWindow(ImVec2 size) {
  Picker& p = g_picker;
  if (g_waiting && !p.open) {
    std::optional<Request> asked;
    {
      std::lock_guard lock(g_asked_mutex);
      asked.swap(g_asked);
      g_waiting = false;
    }
    if (asked) {
      p = Picker{.open = true, .request = std::move(*asked), .generation = p.generation};
      p.focus_shown = gamepad_used_ || SDL_HasGamepad() || GImGui->NavCursorVisible;
      std::error_code ec;
      fs::path start = !p.request.start.empty() ? FromUtf8(p.request.start) : g_last_folder;
      if (!fs::is_directory(start, ec)) start.clear();
      Log("file picker: %s", p.request.folder ? "a folder" : p.request.many ? "files" : "a file");
      Go(start, {}, exe_dir_, t_);
    }
  }
  if (!p.open) return;
  constexpr const char* kPopup = "##file_picker";
  // The press that asked is still down this frame: the picker's own keys from the next.
  const bool first = !p.opened;
  if (first) ImGui::OpenPopup(kPopup);
  p.opened = true;
  if (p.reading) {
    std::optional<Listing> done;
    {
      std::lock_guard lock(p.reading->mutex);
      done.swap(p.reading->done);
    }
    if (done) {
      p.listing = std::move(*done);
      p.reading.reset();
    }
  }

  std::optional<std::vector<std::string>> answer;  // given at the end, the popup closed
  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->Pos);
  ImGui::SetNextWindowSize(size);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 0));
  const bool drawn = ImGui::BeginPopupModal(kPopup, nullptr,
                                            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                                ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
  if (drawn) {
    Board board(size);
    ImGuiContext& g = *GImGui;
    const ImRect window = BoardWindow(size);
    const bool folder_mode = p.request.folder;
    const bool files_mode = !folder_mode && p.request.many;
    const bool places = p.folder.empty();
    // The page's own hints are where these go.
    FillRect(ImRect(ImVec2(window.Min.x, window.Max.y - Px(92.0f)), window.Max), col::kBackground);
    FillRect(window, col::kVeil);

    const float half = std::min(Px(1200.0f), window.GetWidth() - Px(80.0f)) * 0.5f;
    const ImRect card(Snap(ImVec2(window.GetCenter().x - half, window.Min.y + Px(56.0f))),
                      Snap(ImVec2(window.GetCenter().x + half, window.Max.y - Px(104.0f))));
    DrawShadow(card, 28.0f, 40.0f, 120.0f, Hex(0x000000, 179));
    FillRect(card, Hex(0x0F0C0D, 247), 28.0f);
    StrokeRect(card, Hex(0xFFFFFF, 31), 28.0f);
    const float left = card.Min.x + Px(44.0f);
    const float right = card.Max.x - Px(44.0f);

    // --- The title, and the folder shown ---
    constexpr Type kTitle{Font::kTitle, 32, -0.02f};
    constexpr Type kPath{Font::kMonoBold, 18};
    constexpr Type kNote{Font::kUiRegular, 18};
    constexpr Type kName{Font::kUiSemiBold, 21};
    constexpr Type kDetail{Font::kUiRegular, 17};
    float y = card.Min.y + Px(34.0f);
    DrawLabel(kTitle, ImVec2(left, y), col::kText,
              folder_mode ? t_.picker_folder : files_mode ? t_.picker_files : t_.picker_file);
    y += LineHeight(kTitle) + Px(8.0f);
    DrawLabel(kPath, ImVec2(left, y), col::kAccent,
              EllipsizeStart(kPath, places ? std::string(t_.picker_places) : Utf8(p.folder), right - left));
    y += LineHeight(kPath) + Px(18.0f);

    // --- The buttons under the list ---
    std::string accept_text = folder_mode ? t_.picker_use_folder : t_.picker_files;
    if (!p.marked.empty()) accept_text += " (" + std::to_string(p.marked.size()) + ")";
    const bool can_accept = folder_mode ? !places && !p.reading && !p.listing.failed : !p.marked.empty();
    const float pills_top = card.Max.y - Px(32.0f + 56.0f);
    bool accept = false;
    bool cancel = false;
    const ImRect list(ImVec2(left - Px(12.0f), y), ImVec2(right + Px(12.0f), pills_top - Px(22.0f)));

    // --- The list ---
    std::optional<size_t> pressed;
    std::vector<ImGuiID> ids;
    int at = -1;
    BeginScroll("##files", list);
    if (p.focus_wanted) ImGui::SetScrollY(0.0f);
    ImGui::PushID(p.generation);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float row_height = Px(58.0f);
    const float row_right = list.Max.x - Px(16.0f);
    for (size_t i = 0; i < p.listing.entries.size(); ++i) {
      const Entry& entry = p.listing.entries[i];
      const float top = origin.y + float(i) * row_height;
      const ImRect row(ImVec2(list.Min.x, top), ImVec2(row_right, top + row_height - Px(4.0f)));
      const ImGuiID id = ImGui::GetID(int(i));
      ids.push_back(id);
      const ItemState state = Item(id, row);
      if (g.NavId == id) at = int(i);
      if (state.pressed) pressed = i;
      if (!ImGui::IsRectVisible(row.Min, row.Max)) continue;
      const bool marked = !entry.folder && p.marked.contains(Utf8(entry.path));
      if (marked) {
        FillRect(row, Fade(col::kAccent, 0.16f), 14.0f);
      } else if (state.hovered) {
        FillRect(row, Hex(0xFFFFFF, 12), 14.0f);
      }
      const float cy = row.GetCenter().y;
      DrawIcon(marked ? Icon::kCheckCircle : entry.icon, ImVec2(row.Min.x + Px(16.0f), cy - Px(13.0f)), 26.0f,
               entry.folder || marked ? col::kAccent : ink::kWarmQuiet, 1.8f);
      const float room = row.GetWidth() - Px(76.0f);
      const std::string detail = EllipsizeStart(kDetail, entry.detail, room * 0.5f);
      const float detail_width = detail.empty() ? 0.0f : MeasureText(kDetail, detail).x + Px(20.0f);
      LabelMid(kName, row.Min.x + Px(58.0f), cy, col::kText, Ellipsize(kName, entry.name, room - detail_width));
      if (!detail.empty()) {
        LabelMid(kDetail, row.Max.x - Px(18.0f) - (detail_width - Px(20.0f)), cy, ink::kWarmNote, detail);
      }
      if (state.focused) FocusRow(row, 14.0f);
    }
    ImGui::PopID();
    ImGui::Dummy(ImVec2(1.0f, float(p.listing.entries.size()) * row_height));
    EndScroll();

    // What is not in the list, or why it is empty.
    std::string note;
    if (p.reading) {
      if (SDL_GetTicks() - p.reading_since > 200) note = t_.picker_reading;  // not a flash of it
    } else if (p.listing.failed) {
      note = t_.picker_unreadable;
    } else if (p.listing.entries.empty()) {
      note = p.listing.other_files == 0 ? t_.picker_empty : folder_mode ? t_.picker_no_folders : t_.picker_no_files;
    }
    if (!note.empty()) {
      DrawParagraph(kNote, ImVec2(left, y + Px(16.0f)), right - left, 1.4f, ink::kWarmQuiet, note);
    }
    if (p.listing.other_files > 0) {
      char text[128];
      std::snprintf(text, sizeof(text), folder_mode ? t_.picker_files_here : t_.picker_not_shown,
                    int(p.listing.other_files));
      LabelMid(kNote, left, pills_top + Px(28.0f), ink::kWarmNote, text);
    }

    PillSpec cancel_spec;
    cancel_spec.height = 56.0f;
    cancel_spec.font = 19.0f;
    cancel_spec.icon = Icon::kClose;
    ImGuiID accept_id = 0;
    float x = right;
    if (folder_mode || files_mode) {
      const PillSpec accept_spec = MainPill(PadButton::kX, 56.0f, 19.0f);
      x -= PillWidth(accept_spec, accept_text);
      accept = PillButton("##accept", ImVec2(x, pills_top), accept_spec, accept_text, can_accept).pressed;
      accept_id = ImGui::GetItemID();
      x -= Px(16.0f);
    }
    x -= PillWidth(cancel_spec, t_.cancel);
    cancel = PillButton("##cancel", ImVec2(x, pills_top), cancel_spec, t_.cancel).pressed;
    const ImGuiID cancel_id = ImGui::GetItemID();

    // The folder was read: the focus on the row it came from, or the first; with none, on a button.
    if (p.focus_wanted && !p.reading) {
      p.focus_wanted = false;
      size_t row = 0;
      for (size_t i = 0; i < p.listing.entries.size(); ++i) {
        if (!p.focus.empty() && p.listing.entries[i].path == p.focus) row = i;
      }
      RequestFocus(!ids.empty() ? ids[row] : can_accept && accept_id ? accept_id : cancel_id, p.focus_shown);
    }

    // --- The keys ---
    std::vector<Hint> hints;
    const bool on_file = at >= 0 && size_t(at) < p.listing.entries.size() && !p.listing.entries[size_t(at)].folder;
    hints.push_back({HintKey::kA, !on_file ? t_.picker_open : files_mode ? t_.picker_mark : t_.hint_choose});
    if (can_accept && (folder_mode || files_mode)) hints.push_back({HintKey::kX, accept_text.c_str()});
    const bool any_file = !p.listing.entries.empty() && !p.listing.entries.back().folder;  // the folders come first
    if (files_mode && any_file) hints.push_back({HintKey::kY, t_.picker_mark_all});
    if (!places) hints.push_back({HintKey::kView, p.hidden ? t_.picker_hide_hidden : t_.picker_show_hidden});
    hints.push_back({HintKey::kB, places ? t_.cancel : t_.hint_back});
    const BarPress press = BottomBar(window, hints, 72.0f, 30.0f, false);
    auto key = [&](PadButton button) {
      return !first && (ButtonPressed(button) || (press.pressed && press.key == HintKey(int(button))));
    };
    if (press.pressed && press.key == HintKey::kA && at >= 0) pressed = size_t(at);
    if (key(PadButton::kX) && can_accept && (folder_mode || files_mode)) accept = true;
    // The last input says whether the focus shows after a move.
    if (pressed || press.pressed || key(PadButton::kB)) p.focus_shown = PressedByNav();
    const int jump = key(PadButton::kLB) ? -10 : key(PadButton::kRB) ? 10 : 0;
    if (jump && !ids.empty()) RequestFocus(ids[size_t(std::clamp(at + jump, 0, int(ids.size()) - 1))]);

    if (first) {
      // Nothing yet.
    } else if (cancel) {
      answer.emplace();
    } else if (accept) {
      if (folder_mode) {
        answer.emplace({Utf8(p.folder)});
      } else {
        answer.emplace(p.marked.begin(), p.marked.end());
      }
    } else if (key(PadButton::kB) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false)) {
      if (places) {
        if (key(PadButton::kB)) answer.emplace();
      } else if (p.folder == p.place || p.folder == p.folder.root_path() || !p.folder.has_parent_path()) {
        Go({}, p.folder, exe_dir_, t_);
      } else {
        Go(p.folder.parent_path(), p.folder, exe_dir_, t_);
      }
    } else if (key(PadButton::kY) && files_mode && any_file) {
      // All of them, or none when all are.
      bool all = true;
      for (const Entry& e : p.listing.entries) all = all && (e.folder || p.marked.contains(Utf8(e.path)));
      for (const Entry& e : p.listing.entries) {
        if (e.folder) continue;
        if (all) p.marked.erase(Utf8(e.path));
        else p.marked.insert(Utf8(e.path));
      }
    } else if (key(PadButton::kView) && !places) {
      p.hidden = !p.hidden;
      Go(p.folder, at >= 0 ? p.listing.entries[size_t(at)].path : fs::path(), exe_dir_, t_);
    } else if (pressed) {
      const Entry entry = p.listing.entries[*pressed];
      const std::string path = Utf8(entry.path);
      if (entry.folder) {
        if (places) p.place = entry.path;
        Go(entry.path, {}, exe_dir_, t_);
      } else if (!files_mode) {
        answer.emplace({path});
      } else if (!p.marked.erase(path)) {
        p.marked.insert(path);
      }
    }
    if (answer) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }
  ImGui::PopStyleColor();
  ImGui::PopStyleVar(3);
  if (answer) {
    if (!answer->empty()) g_last_folder = p.folder;
    Log("file picker: %d chosen", int(answer->size()));
    const Request request = p.request;
    p = Picker{.generation = p.generation};
    Answer(request, *answer);
  }
}

}  // namespace launcher
