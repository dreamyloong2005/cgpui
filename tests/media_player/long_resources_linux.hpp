#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace long_probe {

inline bool resources() {
  // The directory iterator holds one extra descriptor while enumerating.
  std::error_code ec;
  std::size_t descriptors = 0;
  for (std::filesystem::directory_iterator it("/proc/self/fd", ec), end;
       !ec && it != end; it.increment(ec)) ++descriptors;
  if (ec || !descriptors) return false;

  std::ifstream status("/proc/self/status");
  std::uint64_t resident = 0, peak = 0, anonymous = 0;
  std::string line;
  while (std::getline(status, line)) {
    if (!line.starts_with("VmRSS:") && !line.starts_with("VmHWM:") && !line.starts_with("RssAnon:"))
      continue;
    std::istringstream fields(line);
    std::string name, unit;
    std::uint64_t kib;
    if (!(fields >> name >> kib >> unit) || unit != "kB") return false;
    if (name == "VmRSS:") resident = kib * 1024;
    else if (name == "VmHWM:") peak = kib * 1024;
    else anonymous = kib * 1024;
  }
  if (!status.eof() || !resident || !peak) return false;
  // All byte counts. Anonymous resident memory is not Windows private commit.
  std::cout << " fds=" << descriptors - 1 << " resident_anon=" << anonymous
            << " resident=" << resident << " peak_resident=" << peak << std::endl;
  return true;
}

} // namespace long_probe
