// The web page that controls Rock Band 4 from a phone, a tablet or another PC of the network: its HTTP server, in the
// launcher (Settings > General > Remote control). It runs while the launcher does, the game's time included.
//
// The page never touches the game. It asks this server, which leaves a command for the game (game_link.h); the game
// runs it on its own thread, when it can, and says what became of it.
//
// Who can use it: only addresses of this PC and of private networks are answered, and only with the key. The key is in
// the address of the QR code; the page then keeps it in a cookie. It is made once, in user\web_key.txt: deleting
// that file while the launcher is closed locks every device out until it scans the code again. The key is never logged.
// The player can do without the key (Setup::open, off by default): the address alone then opens the page. A device let
// in that way is not given the key, so turning it off shuts it out again.
//
// The page is in the launcher's language, one of its five (page/texts.js).
//
// The page's files and fonts are resources of gxnova.dll (res/launcher.rc): nothing comes from the internet.

#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include <nlohmann/json.hpp>

#include "people.h"

namespace launcher::web {

// What the server needs of the launcher.
struct Host {
  std::filesystem::path exe_dir;
  std::filesystem::path data_dir;  // the launcher's own (user\), for the key
  std::string title_id;     // the add-ons' folder in addcont\ (CUSA02084)
  // A file of the page: "index.html", "app.js", a font; its bytes, or "" when there is none. Any thread.
  std::function<std::string(const std::string&)> file;
  // The name of a source code of songs ("rb3" is "Rock Band 3"). The songs' thread.
  std::function<std::string(const std::string&)> source_name;
  // Who each of the game's four players is, with who they can be; and one of them changed (1 to 4, "profile:<id>",
  // "name:<name>" or "" for nobody): "" when saved, else what is wrong. In Tick only.
  std::function<nlohmann::json()> read_players;
  std::function<std::string(int, const std::string&)> write_player;
  // The profiles, and who plays: the launcher's as they are now. In Tick only.
  std::function<People()> people;
  // A new profile, {"name", "avatar", "color"}: "" when made, else what is wrong. In Tick only.
  std::function<std::string(const nlohmann::json&)> create_profile;
  // Makes the launcher's thread come to Tick soon. Any thread.
  std::function<void()> wake;
  std::function<void(const std::string&)> log;
  std::function<std::string()> network_address;  // this PC's, "192.168.1.20"; "" without a network
};

struct Setup {
  bool on = false;
  int port = 0;
  bool open = false;     // the address alone opens the page
  std::string language;  // the launcher's: "en", "de", "es", "fr" or "it"
  std::string qr;        // off, pause, song
  std::string corner;    // of the QR code: top-left, top-right, bottom-left, bottom-right
  std::string size;      // of the QR code, in percent of its normal size
  bool operator==(const Setup&) const = default;
};

enum class Status { kOff, kStarting, kOn, kFailed };

class Server {
 public:
  explicit Server(Host host);
  ~Server();

  // The launcher's thread, often. `logs`: the folder of the game's log.
  void Tick(const Setup& setup, bool game_running, const std::filesystem::path& logs);
  // The songs of the game's folder may have changed.
  void ReadSongsAgain();

  Status status() const;
  // The page's address on the network, without the key: "http://192.168.1.20:8480".
  std::string Address() const;
  // The page's address on this PC, with the key.
  std::string LocalAddress() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace launcher::web
