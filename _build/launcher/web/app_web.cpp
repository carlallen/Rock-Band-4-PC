// The launcher's side of its web page (server.h): the page's files, the players and their profiles for it, and the rows
// of Settings > General > Remote control.

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <SDL3/SDL_events.h>
#endif

#include <nlohmann/json.hpp>

#include "app.h"
#include "convert.h"
#include "dlc.h"  // GameUserDataFolder
#include "launcher_log.h"
#include "launcher_version.h"
#include "net.h"
#include "profile_art.h"
#include "profile_store.h"
#include "project.h"
#include "resources.h"
#include "server.h"
#include "settings_rows.h"
#include "ui/ui.h"

namespace launcher {

namespace {

using nlohmann::json;

// The page's files, by their name in its addresses.
struct PageFile {
  const char* name;
  int resource;
};
constexpr PageFile kPageFiles[] = {
    {"index.html", IDR_WEB_INDEX},         {"locked.html", IDR_WEB_LOCKED},
    {"style.css", IDR_WEB_STYLE},          {"app.js", IDR_WEB_APP},
    {"search.js", IDR_WEB_SEARCH},         {"texts.js", IDR_WEB_TEXTS},
    {"text.ttf", IDR_FONT_REGULAR},        {"text-semibold.ttf", IDR_FONT_SEMIBOLD},
    {"title.ttf", IDR_FONT_DISPLAY_SEMIBOLD},
};

// The page's name of a launcher's language (kLauncherLanguages; page/texts.js).
const char* PageLanguage(uint32_t language) {
  switch (language) {
    case 3:
      return "de";
    case 4:
      return "fr";
    case 5:
      return "es";
    case 6:
      return "it";
    default:
      return "en";
  }
}

// The pictures of the built-in avatars, "avatar-fox.svg"; any other name is the photo's place without it.
std::string AvatarFile(const std::string& name) {
  constexpr std::string_view kBefore = "avatar-", kAfter = ".svg";
  if (!name.starts_with(kBefore) || !name.ends_with(kAfter)) return {};
  const profiles::Avatar* const avatar = profiles::FindAvatar(name.substr(kBefore.size(), name.size() - kBefore.size() - kAfter.size()));
  return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'>" +
         std::string(avatar ? avatar->body : profiles::kPhotoPlaceholder) + "</svg>";
}

bool ToggleOn(const Options& o, std::string_view cvar) {
  for (size_t i = 0; i < game::kToggles.size(); ++i) {
    if (game::kToggles[i].cvar == cvar) return o.toggles[i];
  }
  return false;
}

std::string ChoiceValue(const Options& o, const char* cvar) {
  for (size_t i = 0; i < game::kChoices.size(); ++i) {
    const game::Choice& choice = game::kChoices[i];
    if (std::string_view(choice.cvar) == cvar) return choice.values[size_t(std::clamp(o.choices[i], 0, int(choice.values.size()) - 1))];
  }
  return {};
}

}  // namespace

bool App::WebServerOn() const { return ToggleOn(settings_.o, "rb4_web_server"); }

void App::WebTick() {
  if (!web_) {
    // Made when it is first turned on: the page off costs nothing.
    if (!WebServerOn()) return;
    web::Host host;
    host.exe_dir = exe_dir_;
    host.data_dir = GameUserDataFolder(exe_dir_);
    host.title_id = GAME_PS4_TITLE_ID;
    host.file = [](const std::string& name) -> std::string {
      for (const PageFile& file : kPageFiles) {
        if (name == file.name) return std::string(ui::Resource(file.resource));
      }
      return AvatarFile(name);
    };
    host.source_name = [exe_dir = exe_dir_, known = std::make_shared<std::map<std::string, std::string>>()](const std::string& code) {
      const auto it = known->find(code);
      if (it != known->end()) return it->second;
      // The two the game names itself; the others as it shows them (rb4_sources.txt first).
      const std::string name = code == "rb4" ? "Rock Band 4" : code == "rb4_rivals" ? "Rock Band Rivals" : SourceName(exe_dir, code);
      return known->emplace(code, name).first->second;
    };
    // Who each player is: a profile, or a name typed ("text": what goes before it).
    host.read_players = [this] {
      if (GameRunning()) ReloadGameRows(settings_);  // the game's own menu may have changed some
      json players = json::array();
      for (int n = 1; n <= 4 && store_.Current(); ++n) {
        json row = {{"player", n}, {"values", json::array()}};
        const auto can_be = [&](const std::string& value, const std::string& label) { row["values"].push_back({{"value", value}, {"label", label}}); };
        // Player 1's is the launcher's current profile, which no other player can have.
        if (n > 1) can_be("", "");
        for (const profiles::Profile& profile : store_.profiles) {
          if (n == 1 || profile.id != store_.current) can_be("profile:" + profile.id, profile.name);
        }
        const profiles::Profile* const own = PlayerProfile(n);
        const std::string name = PlayerName(n);
        row["value"] = own ? "profile:" + own->id : name.empty() ? name : "name:" + name;
        if (n > 1) row["text"] = "name:";
        players.push_back(std::move(row));
      }
      return json{{"players", std::move(players)}};
    };
    host.write_player = [this](int player, const std::string& who) -> std::string {
      constexpr std::string_view kProfile = "profile:";
      if (GameRunning()) ReloadGameRows(settings_);
      Options changed = settings_.o;
      std::string first;  // player 1's new profile: the launcher's current one, not an option
      if (player == 1) {
        if (store_.read_only || !who.starts_with(kProfile) || !store_.Find(who.substr(kProfile.size()))) return "bad-choice";
        first = who.substr(kProfile.size());
      } else if (!GivePlayer(changed, player, who)) {
        return "bad-choice";
      }
      std::swap(settings_.o, changed);
      FitPlayerProfiles();
      if (SaveOptions(settings_)) {
        if (!first.empty()) SwitchProfile(first);
        return {};
      }
      std::swap(settings_.o, changed);
      FitPlayerProfiles();
      return "not-saved";
    };
    host.people = [this] { return WebPeople(); };
    host.create_profile = [this](const json& asked) -> std::string {
      const auto text = [&](const char* key) { return asked.is_object() && asked.contains(key) && asked[key].is_string() ? asked[key].get<std::string>() : std::string(); };
      const std::string name = profiles::Clip(profiles::Trim(text("name")), profiles::kNameMax), avatar = text("avatar");
      const int64_t color = asked.is_object() && asked.contains("color") && asked["color"].is_number_integer() ? asked["color"].get<int64_t>() : -1;
      if (name.empty() || std::any_of(name.begin(), name.end(), [](char c) { return static_cast<unsigned char>(c) < ' '; })) return "bad-name";
      if (!profiles::FindAvatar(avatar) || color < 0 || color >= int64_t(profiles::kColors.size())) return "not-a-command";
      if (!store_.Current()) return "no-first-profile";  // the launcher asks for that one itself
      // The launcher keeps its own current profile: Create makes the new one current.
      const std::string current = store_.current;
      const bool made = profiles::Create(store_, name, avatar, int(color), RECOMP_LAUNCHER_VERSION_STR) != nullptr;
      if (store_.current != current) {
        store_.current = current;
        profiles::Save(store_, RECOMP_LAUNCHER_VERSION_STR);
      }
      return made ? "" : "not-saved";
    };
#ifdef _WIN32
    host.wake = [thread = GetCurrentThreadId()] { PostThreadMessageW(thread, WM_NULL, 0, 0); };
#else
    host.wake = [] {
      SDL_Event event{};
      event.type = SDL_EVENT_USER;
      SDL_PushEvent(&event);
    };
#endif
    host.log = [](const std::string& text) { Log("%s", text.c_str()); };
    host.network_address = []() -> std::string {
      const std::vector<net::LocalAddress> addresses = net::LocalAddresses();
      return addresses.empty() ? std::string() : addresses.front().address;
    };
    web_ = std::make_shared<web::Server>(std::move(host));
  }
  web::Setup setup;
  setup.on = WebServerOn();
  setup.port = settings_.o.web_port;
  setup.open = ToggleOn(settings_.o, "rb4_web_open");
  setup.language = PageLanguage(language_);
  setup.qr = ChoiceValue(settings_.o, "rb4_web_qr");
  setup.corner = ChoiceValue(settings_.o, "rb4_web_qr_corner");
  setup.size = ChoiceValue(settings_.o, "rb4_web_qr_size");
  web_->Tick(setup, game_running_, web_logs_.empty() ? exe_dir_ / "logs" : web_logs_);
}

web::People App::WebPeople() const {
  web::People people;
  for (const profiles::Profile& profile : store_.profiles) {
    web::Profile one;
    one.id = profile.id;
    one.name = profile.name;
    one.avatar = profile.avatar;
    one.color = profiles::kColors[size_t(std::clamp(profile.color, 0, int(profiles::kColors.size()) - 1))];
    one.current = profile.id == store_.current;
    if (profile.avatar == profiles::kPhoto) one.photo = profile.folder / L"avatar.png";
    one.home = ProfileHome(profile.id);
    if (!store_.read_only) one.stats = profiles::PlaytimeFile(profile.folder, game::kTitleId).replace_extension(L".songs.json");
    people.profiles.push_back(std::move(one));
  }
  for (int n = 1; n <= 4; ++n) {
    const profiles::Profile* const profile = PlayerProfile(n);
    people.players[size_t(n - 1)] = {PlayerName(n), profile ? profile->id : std::string()};
  }
  for (const profiles::Avatar& avatar : profiles::kAvatars) people.avatars.push_back(avatar.key);
  people.colors.assign(profiles::kColors.begin(), profiles::kColors.end());
  return people;
}

void App::WebGameStarts() {
  web_logs_ = exe_dir_ / "logs";  // the game's, online too
}

void App::WebStop() { web_.reset(); }

void App::WebSongsChanged() {
  if (web_) web_->ReadSongsAgain();
}

std::vector<OptionRow> App::WebRows(const Options& o) {
  const game::GameTexts& own = game::GameTextsFor(language_);
  const bool on = WebServerOn();
  const web::Status status = web_ && on ? web_->status() : web::Status::kOff;
  std::vector<OptionRow> rows;
  {
    OptionRow row;
    row.id = "web_port";
    row.title = own.web_port;
    row.sub = status == web::Status::kFailed ? own.web_failed_hint : own.web_port_hint;
    row.help = own.web_port_help;
    row.values = {std::to_string(o.web_port)};
    row.child = true;
    if (on) {
      row.icon = ui::Icon::kPencil;
      row.activate = [this] {
        const game::GameTexts& texts = game::GameTextsFor(language_);
        OpenTextSheet(texts.web_group, texts.web_port, texts.web_port_sheet, std::to_string(settings_.o.web_port),
                      std::to_string(kWebPort), 5, [this](const std::string& text) -> std::string {
                        const int port = OnlinePortOf(text);  // 1024 to 65535
                        if (!port) return game::GameTextsFor(language_).web_port_invalid;
                        settings_.o.web_port = port;
                        Changed();
                        return {};
                      });
      };
    } else {
      row.locked = true;
      row.locked_value = std::to_string(o.web_port);
    }
    rows.push_back(std::move(row));
  }
  {
    OptionRow row;
    row.id = "web_address";
    row.title = own.web_address;
    row.sub = status == web::Status::kFailed ? own.web_failed_hint
              : on && ToggleOn(o, "rb4_web_open") ? own.web_address_open_hint
                                                  : own.web_address_hint;
    row.help = own.web_address_help;
    row.child = true;
    switch (status) {
      case web::Status::kOn:
        row.values = {web_->Address()};
        row.activate = [this] {
          if (web_) OpenUrl(web_->LocalAddress().c_str());
        };
        break;
      case web::Status::kFailed:
        row.values = {own.web_failed};
        break;
      default:
        row.values = {on ? own.web_starting : own.web_off};
        break;
    }
    if (status != web::Status::kOn) {
      row.locked = true;
      row.locked_value = row.values.front();
    }
    rows.push_back(std::move(row));
  }
  return rows;
}

}  // namespace launcher
