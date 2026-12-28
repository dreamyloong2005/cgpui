#pragma once

#include "text_mark_ranges_internal.hpp"

#include <cstdint>

namespace cgpui::detail {

// Shared by the editor cursor and renderer columns. Exclude spacing
// letters (including U+07F4 and U+1E94B), digits and the end of ayah.
[[nodiscard]] constexpr bool text_combining_mark(std::uint32_t cp) {
  if (cp < 0x0300) return false;
  if (cp <= 0x036f) return true;
  if (cp < 0x0600)
    return (cp >= 0x0591 && cp <= 0x05bd) || cp == 0x05bf ||
           cp == 0x05c1 || cp == 0x05c2 || cp == 0x05c4 || cp == 0x05c5 || cp == 0x05c7;
  if (cp < 0x0900) return cursive_combining_mark(cp);
  return cp == 0xfb1e || (cp >= 0x1ab0 && cp <= 0x1aff) || (cp >= 0x1dc0 && cp <= 0x1dff) ||
         (cp >= 0x20d0 && cp <= 0x20ff) || (cp >= 0xfe20 && cp <= 0xfe2f) ||
         (cp >= 0x1e944 && cp <= 0x1e94a);
}

} // namespace cgpui::detail
