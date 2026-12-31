// The launcher's network calls on Linux (net.h): HTTP through curl (on SteamOS and every desktop), the local addresses
// through getifaddrs. The router is not asked (UPnP): the port is forwarded by hand there. net.cpp is the Windows
// build's, through WinHTTP.

#ifndef _WIN32

#include "net.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>

#include <cctype>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <thread>

#include "game.h"
#include "launcher_version.h"
#include "posix.h"

namespace launcher::net {
namespace {

std::string UserAgent() { return std::string(game::kLauncherName) + "/" + RECOMP_LAUNCHER_VERSION_STR; }

}  // namespace

Response Get(const std::string& url, const char* accept, int seconds) {
  Response response;
  std::vector<std::string> arguments = {"-sS", "-L", "--max-time", std::to_string(seconds ? seconds : 30), "-A", UserAgent(), "-D", "-",
                                        "-w", "\n%{http_code}"};
  if (accept) {
    arguments.push_back("-H");
    arguments.push_back(std::string("Accept: ") + accept);
  }
  arguments.push_back(url);
  posix::Child curl;
  posix::Child::Options options;
  options.capture_output = true;
  options.system_program = true;
  std::string error;
  if (!curl.Start("/usr/bin/curl", arguments, options, &error)) {
    response.error = "curl: " + error;
    return response;
  }
  std::string output;
  char buffer[16384];
  for (;;) {
    long read = curl.ReadOutput(buffer, sizeof(buffer), 1000);
    if (read < 0) break;
    output.append(buffer, size_t(read));
  }
  curl.Wait(-1);
  // The status after the last newline (-w), the headers (-D -) before the body: after redirects, one block each.
  size_t last = output.rfind('\n');
  if (last == std::string::npos) {
    response.error = output.empty() ? "no answer" : output;
    return response;
  }
  response.status = std::atoi(output.c_str() + last + 1);
  output.resize(last);
  size_t body = 0;
  for (;;) {
    size_t end = output.find("\r\n\r\n", body);
    if (end == std::string::npos || output.compare(body, 5, "HTTP/") != 0) break;
    std::string headers = output.substr(body, end - body);
    body = end + 4;
    for (char& c : headers) c = char(std::tolower(static_cast<unsigned char>(c)));
    response.rate_limited = (response.status == 403 || response.status == 429) &&
                            headers.find("x-ratelimit-remaining: 0") != std::string::npos;
  }
  response.body = output.substr(body);
  if (response.status == 0) {
    response.error = curl.ExitCode() ? "curl ended with " + std::to_string(curl.ExitCode()) : "no answer";
    response.body.clear();
  }
  return response;
}

Response AskDevice(const std::string& url, const char* method, const std::vector<std::string>& headers,
                   const std::string& body) {
  std::vector<std::string> arguments = {"-sS", "-k", "--noproxy", "*", "--max-time", "5", "-X", method, "-w", "\n%{http_code}"};
  for (const std::string& header : headers) {
    arguments.push_back("-H");
    arguments.push_back(header);
  }
  if (!body.empty()) {
    arguments.push_back("--data-raw");
    arguments.push_back(body);
  }
  arguments.push_back(url);
  posix::Child curl;
  posix::Child::Options options;
  options.capture_output = true;
  options.system_program = true;
  Response response;
  if (!curl.Start("/usr/bin/curl", arguments, options, &response.error)) return response;
  std::string output;
  char buffer[16384];
  for (;;) {
    const long read = curl.ReadOutput(buffer, sizeof(buffer), 1000);
    if (read < 0) break;
    output.append(buffer, size_t(read));
  }
  curl.Wait(-1);
  const size_t last = output.rfind('\n');
  if (last != std::string::npos) response.status = std::atoi(output.c_str() + last + 1);
  if (response.status == 0) {
    response.error = "no answer";
  } else {
    response.body = output.substr(0, last);
  }
  return response;
}

bool Download(const std::string& url, const std::filesystem::path& file,
              const std::function<void(uint64_t done, uint64_t total)>& progress, const std::atomic<bool>& cancel,
              std::string* error) {
  posix::Child curl;
  posix::Child::Options options;
  options.quiet = true;
  options.system_program = true;
  std::string start_error;
  if (!curl.Start("/usr/bin/curl", {"-sS", "-L", "-f", "-A", UserAgent(), "-o", file.string(), url}, options,
                  &start_error)) {
    if (error) *error = "curl: " + start_error;
    return false;
  }
  while (!curl.Wait(200)) {
    if (cancel) {
      curl.Kill();
      std::error_code ec;
      std::filesystem::remove(file, ec);
      if (error) *error = "cancelled";
      return false;
    }
    std::error_code ec;
    uint64_t done = std::filesystem::file_size(file, ec);
    if (progress && !ec) progress(done, 0);
  }
  if (curl.ExitCode() != 0) {
    if (error) *error = "curl ended with " + std::to_string(curl.ExitCode());
    std::error_code ec;
    std::filesystem::remove(file, ec);
    return false;
  }
  return true;
}

std::vector<LocalAddress> LocalAddresses() {
  // The interfaces with a default route, first in the answer: not Docker's or a virtual machine's network.
  std::set<std::string> with_gateway;
  std::ifstream routes("/proc/net/route");
  for (std::string line; std::getline(routes, line);) {
    std::istringstream words(line);
    std::string name, destination, gateway, flags, references, use, metric, mask;
    words >> name >> destination >> gateway >> flags >> references >> use >> metric >> mask;
    if (destination == "00000000" && mask == "00000000" && gateway != "00000000") with_gateway.insert(name);
  }
  std::vector<LocalAddress> addresses, others;
  ifaddrs* list = nullptr;
  if (getifaddrs(&list) != 0) return addresses;
  for (ifaddrs* entry = list; entry; entry = entry->ifa_next) {
    if (!entry->ifa_addr || entry->ifa_addr->sa_family != AF_INET || (entry->ifa_flags & IFF_LOOPBACK) ||
        !(entry->ifa_flags & IFF_UP)) {
      continue;
    }
    char text[INET_ADDRSTRLEN] = {};
    const auto* address = reinterpret_cast<const sockaddr_in*>(entry->ifa_addr);
    if ((ntohl(address->sin_addr.s_addr) >> 16) == 0xA9FE) continue;  // 169.254.x.x: no DHCP answer
    if (inet_ntop(AF_INET, &address->sin_addr, text, sizeof(text))) {
      const std::string name = entry->ifa_name ? entry->ifa_name : "";
      (with_gateway.contains(name) ? addresses : others).push_back({text, name});
    }
  }
  freeifaddrs(list);
  addresses.insert(addresses.end(), others.begin(), others.end());
  return addresses;
}

RouterAddress AskRouter() { return {}; }

}  // namespace launcher::net

#endif  // _WIN32
