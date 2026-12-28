#pragma once

#include "tile_internal.hpp"

#include <cstddef>

namespace cgpui::maps::mvt {

// Thrown only during decoding. The tile boundary converts failures to
// unexpected, never exposing a partially decoded tile.
struct DecodeError {
  const char* reason;
};

void check_stop(const std::stop_token& stop);

struct Field {
  std::uint32_t number;
  unsigned type;
  std::uint64_t scalar = 0;
  Bytes payload{};

  [[nodiscard]] std::uint32_t integer() const;
  [[nodiscard]] Bytes message() const;
  [[nodiscard]] std::string_view text(std::size_t limit) const;
  void append(std::vector<std::uint32_t>& out, std::size_t limit, const std::stop_token& stop) const;
};

[[nodiscard]] Field next_field(Bytes& input, const std::stop_token& stop);

} // namespace cgpui::maps::mvt
