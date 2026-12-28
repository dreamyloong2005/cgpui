#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace effect_test {

// Minimal container-shaped data for CPU tests only, never submitted to a device.
inline std::vector<std::byte> package() {
  std::vector<std::byte> result;
  auto word = [&](std::uint32_t value) {
    for (int i = 0; i < 4; ++i) result.push_back(std::byte((value >> (8 * i)) & 255));
  };
  word(0x46454743);
  word(1);
  for (unsigned tag = 1; tag <= 4; ++tag) {
    word(tag);
    word(32);
    const auto offset = result.size();
    word(0);
    word(tag <= 2 ? 0x43425844 : 0x07230203);
    word(tag <= 2 ? 0 : 0x00010300);
    for (int i = 2; i < 8; ++i) word(i == 6 ? 32 : 0);
    std::uint32_t hash = 2166136261u;
    for (auto i = offset + 4; i < result.size(); ++i)
      hash = (hash ^ std::to_integer<unsigned>(result[i])) * 16777619u;
    for (int i = 0; i < 4; ++i) result[offset + i] = std::byte((hash >> (8 * i)) & 255);
  }
  return result;
}

} // namespace effect_test
