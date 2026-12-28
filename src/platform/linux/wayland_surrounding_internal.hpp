#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace cgpui {

// The text-input-v3 string is NUL-terminated and has a 4000-byte limit.
// Offsets refer only to this copy, never to the full window placement.
struct WaylandSurrounding {
  std::string text;
  std::int32_t cursor = 0;
  std::int32_t anchor = 0;
};

[[nodiscard]] WaylandSurrounding wayland_surrounding(
    std::string_view text, std::size_t cursor, std::size_t anchor);

} // namespace cgpui
