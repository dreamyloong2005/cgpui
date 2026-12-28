#pragma once

#include <cstdint>

namespace cgpui::detail {

// Sorted, inclusive. Keep this small subset separate from the renderer's
// Unicode bidi table: headless text editing doesn't link a renderer.
inline constexpr std::uint16_t cursive_mark_ranges[][2]{
    {0x0610, 0x061a}, {0x064b, 0x065f}, {0x0670, 0x0670}, {0x06d6, 0x06dc},
    {0x06df, 0x06e4}, {0x06e7, 0x06e8}, {0x06ea, 0x06ed}, {0x0711, 0x0711},
    {0x0730, 0x074a}, {0x07eb, 0x07f3}, {0x07fd, 0x07fd}, {0x0859, 0x085b},
    {0x0897, 0x089f}, {0x08ca, 0x08e1}, {0x08e3, 0x08ff},
};

[[nodiscard]] constexpr bool cursive_combining_mark(std::uint32_t cp) {
  for (const auto& range : cursive_mark_ranges) {
    if (cp <= range[1]) return cp >= range[0];
  }
  return false;
}

} // namespace cgpui::detail
