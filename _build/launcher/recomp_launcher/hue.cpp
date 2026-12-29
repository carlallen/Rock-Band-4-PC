// The connection to a Philips Hue bridge (hue.h).

#include "hue.h"

#include <chrono>
#include <thread>

#include <nlohmann/json.hpp>

#include "launcher_log.h"
#include "net.h"

namespace launcher {
namespace {

using Json = nlohmann::json;

// The bridge on this network, by Philips' own list of the bridges behind the same internet address.
std::string FindBridge() {
  const net::Response answer = net::Get("https://discovery.meethue.com/", "application/json", 8);
  const Json list = Json::parse(answer.body, nullptr, false);
  if (answer.status != 200 || !list.is_array()) {
    Log("hue: no list of bridges: %s", answer.status ? ("status " + std::to_string(answer.status)).c_str() : answer.error.c_str());
    return {};
  }
  for (const Json& bridge : list) {
    if (bridge.is_object() && bridge.contains("internalipaddress") && bridge["internalipaddress"].is_string()) {
      return bridge["internalipaddress"].get<std::string>();
    }
  }
  return {};
}

std::string Text(const Json& object, const char* name) {
  return object.is_object() && object.contains(name) && object[name].is_string() ? object[name].get<std::string>() : std::string();
}

}  // namespace

void HueConnection::Set(State state, std::string why) {
  std::lock_guard lock(mutex_);
  status_.state = state;
  status_.why = std::move(why);
}

HueConnection::Status HueConnection::Get() const {
  std::lock_guard lock(mutex_);
  return status_;
}

bool HueConnection::Running() const {
  std::lock_guard lock(mutex_);
  return status_.state == State::kLooking || status_.state == State::kPressButton;
}

bool HueConnection::TakeNew(Status* status) {
  std::lock_guard lock(mutex_);
  if (!new_) return false;
  new_ = false;
  *status = status_;
  return true;
}

void HueConnection::Start(const std::string& address) {
  if (Running()) return;
  Stop();
  cancel_ = false;
  {
    std::lock_guard lock(mutex_);
    status_ = {};
    status_.state = State::kLooking;
  }
  task_ = std::async(std::launch::async, [this, address] {
    try {
      Run(address);
    } catch (const std::exception& e) {
      Log("hue: an answer of the bridge cannot be read: %s", e.what());
      Set(State::kFailed, "The bridge's answer could not be read.");
    }
  });
}

void HueConnection::Stop() {
  cancel_ = true;
  if (task_.valid()) task_.wait();
}

void HueConnection::Run(std::string address) {
  if (address.empty()) address = FindBridge();
  if (address.empty()) {
    Log("hue: no bridge found on the network");
    return Set(State::kNotFound);
  }
  const std::string bridge = "https://" + address;
  const std::string who = Json{{"devicetype", "rb4pc#launcher"}, {"generateclientkey", true}}.dump();
  std::string key, client_key;
  int silent = 0;
  // The bridge gives the keys only in the half minute after a press of its button: it is asked each second.
  const auto start = std::chrono::steady_clock::now();
  while (key.empty()) {
    if (cancel_) return Set(State::kIdle);
    const net::Response answer = net::AskDevice(bridge + "/api", "POST", {"Content-Type: application/json"}, who);
    const Json reply = Json::parse(answer.body, nullptr, false);
    if (answer.status == 200 && reply.is_array() && !reply.empty() && reply[0].is_object()) {
      silent = 0;
      const Json& first = reply[0];
      if (first.contains("success")) {
        key = Text(first["success"], "username");
        client_key = Text(first["success"], "clientkey");
        if (key.empty() || client_key.empty()) {
          Log("hue: the bridge at %s gave no key for its light stream", address.c_str());
          return Set(State::kFailed, "This bridge cannot stream lights. The square bridge can.");
        }
        break;
      }
      const Json error = first.value("error", Json::object());
      if (error.value("type", 0) != 101) {
        const std::string why = Text(error, "description");
        Log("hue: the bridge at %s said: %s", address.c_str(), why.c_str());
        return Set(State::kFailed, why.empty() ? "The bridge refused." : "The bridge said: " + why);
      }
      if (Get().state != State::kPressButton) {
        Log("hue: the bridge at %s waits for its button", address.c_str());
        Set(State::kPressButton);
      }
    } else if (++silent == 3 || answer.status != 0) {
      Log("hue: nothing answers as a bridge at %s: %s", address.c_str(),
          answer.status ? ("status " + std::to_string(answer.status)).c_str() : answer.error.c_str());
      return Set(State::kNoAnswer);
    }
    if (std::chrono::steady_clock::now() - start > std::chrono::seconds(60)) {
      Log("hue: the bridge's button was not pressed");
      return Set(State::kNotPressed);
    }
    for (int i = 0; i < 10 && !cancel_; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  std::vector<Area> areas;
  const net::Response answer = net::AskDevice(bridge + "/clip/v2/resource/entertainment_configuration", "GET",
                                              {"hue-application-key: " + key});
  const Json reply = Json::parse(answer.body, nullptr, false);
  const bool known = answer.status == 200 && reply.is_object() && reply.contains("data") && reply["data"].is_array();
  if (known) {
    for (const Json& area : reply["data"]) {
      if (!area.is_object()) continue;
      areas.push_back({Text(area.value("metadata", Json::object()), "name"),
                       area.contains("channels") && area["channels"].is_array() ? int(area["channels"].size()) : 0});
    }
  }
  Log("hue: connected to the bridge at %s, %d entertainment areas%s", address.c_str(), int(areas.size()),
      known ? "" : " (no answer about them)");
  std::lock_guard lock(mutex_);
  status_ = {State::kConnected, {}, address, key, client_key, std::move(areas), known};
  new_ = true;
}

}  // namespace launcher
