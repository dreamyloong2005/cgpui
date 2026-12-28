#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <stop_token>

namespace cgpui::media::mjpeg {

using Bytes = std::span<const std::uint8_t>;

struct Codes {
  // Canonical code ranges, indexed by code length minus one.
  std::array<unsigned, 16> first{}, end{}, base{};
  Bytes symbols;
  bool assign(Bytes counts, Bytes values);
};

struct Component {
  const Codes* dc = nullptr;
  const Codes* ac = nullptr;
  unsigned blocks = 0;
};

bool complete_scan(Bytes data, std::span<const Component> components,
                   unsigned columns, unsigned rows, std::stop_token stop);

} // namespace cgpui::media::mjpeg
