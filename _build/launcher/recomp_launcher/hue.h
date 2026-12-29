// Settings > Stage Kit > Philips Hue (Rock Band 4): the launcher becomes known to the Hue bridge, once, by a press of
// the bridge's button. The keys the bridge gives are the game's too, which sends the lights itself
// (src/rb4native/host/hue.cpp; patches/0258-philips-hue.patch).

#pragma once

#include <atomic>
#include <future>
#include <mutex>
#include <string>
#include <vector>

namespace launcher {

class HueConnection {
 public:
  enum class State {
    kIdle,         // not asked since the launcher opened
    kLooking,      // for the bridge
    kPressButton,  // waiting for its button
    kConnected,    // the keys are here
    kNotFound,     // no bridge was found on the network
    kNoAnswer,     // nothing answers as a bridge at the address
    kNotPressed,   // the button was not pressed in time
    kFailed,       // the bridge said no (`why`)
  };
  struct Area {
    std::string name;
    int lights = 0;
  };
  struct Status {
    State state = State::kIdle;
    std::string why;
    std::string address, key, client_key;  // kConnected
    std::vector<Area> areas;               // its entertainment areas
    bool areas_known = false;              // the bridge answered with them
  };

  ~HueConnection() { Stop(); }
  // `address`: as typed, "" to look for the bridge. On a thread of its own; nothing while one runs.
  void Start(const std::string& address);
  bool Running() const;
  Status Get() const;
  // True once for each connection made: what it gave is to be saved.
  bool TakeNew(Status* status);
  // Ends it, and waits for its thread (a few seconds at most).
  void Stop();

 private:
  void Run(std::string address);
  void Set(State state, std::string why = {});

  mutable std::mutex mutex_;
  Status status_;
  bool new_ = false;
  std::atomic<bool> cancel_{false};
  std::future<void> task_;
};

}  // namespace launcher
