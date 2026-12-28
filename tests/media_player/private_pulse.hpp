#pragma once

// Only used in the private PulseAudio probes. Never accept a fallback
// address list or the desktop socket inherited by the test runner.
#include <cstdlib>
#include <filesystem>
#include <poll.h>
#include <string>
#include <string_view>
#include <unistd.h>

namespace private_pulse {

inline std::string_view env(const char* key) {
  const auto* value = std::getenv(key);
  return value ? value : "";
}

inline bool socket_ready() {
  const auto server = env("PULSE_SERVER"), folder = env("PULSE_RUNTIME_PATH");
  std::error_code ec;
  return folder.starts_with("/tmp/cgpui-pa-") && folder.find('/', 5) == folder.npos &&
         server == "unix:" + std::string(folder) + "/native" &&
         server.find_first_of(" \t\n\r\f\v") == server.npos && std::filesystem::is_socket(server.substr(5), ec);
}

inline bool acknowledge(char expected) {
  pollfd input{STDIN_FILENO, POLLIN, 0};
  char ack = 0;
  return poll(&input, 1, 10'000) == 1 && read(STDIN_FILENO, &ack, 1) == 1 && ack == expected;
}

} // namespace private_pulse
