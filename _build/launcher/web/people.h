// The players' profiles as the web page knows them, and who each of the game's four players is: the launcher's own
// (recomp_launcher/profile_store.h), given to the server at each Tick (server.h).

#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace launcher::web {

struct Profile {
  std::string id;
  std::string name;
  std::string avatar;    // "fox", or "photo"
  uint32_t color = 0;    // 0xRRGGBB
  bool current = false;  // the launcher's
  std::filesystem::path photo;  // its picture, when the avatar is "photo"
  std::filesystem::path stats;  // its songs in this game (play_stats.h)
  std::string home;             // the folder of its saves in user\home\, which is how the game names it
  bool operator==(const Profile&) const = default;
};

// Who one of the game's players is: a profile, or only a name; neither for nobody in particular.
struct Player {
  std::string name;
  std::string profile;  // an id
  bool operator==(const Player&) const = default;
};

struct People {
  std::vector<Profile> profiles;
  std::array<Player, 4> players;     // the game's players 1 to 4
  std::vector<std::string> avatars;  // those a new profile can have
  std::vector<uint32_t> colors;
  bool operator==(const People&) const = default;

  const Profile* Find(std::string_view id) const {
    const auto it = std::find_if(profiles.begin(), profiles.end(), [&](const Profile& each) { return each.id == id; });
    return it == profiles.end() ? nullptr : &*it;
  }

  // Who the game's player `n` (1 to 4) is: the profile they have in the game, where they can change it (`home`, "" for
  // none); else the launcher's for this player, unless somebody else in the game has that one (`homes`: everybody's).
  Player Who(int n, const std::string& home, const std::vector<std::string>& homes) const {
    for (const Profile& each : profiles) {
      if (!home.empty() && each.home == home) return {each.name, each.id};
    }
    const Player& given = players[size_t(n - 1)];
    const Profile* const own = Find(given.profile);
    return own && !own->home.empty() && std::find(homes.begin(), homes.end(), own->home) != homes.end() ? Player{} : given;
  }
};

}  // namespace launcher::web
