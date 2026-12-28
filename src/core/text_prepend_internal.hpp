#pragma once

namespace cgpui::detail {

// Unicode 17.0 GraphemeBreakProperty.txt, GB9b. Unlike Extend, a prefix
// joins the next scalar, not the preceding one. Keep the ASCII path cheap.
[[nodiscard]] constexpr bool text_prepend(char32_t cp) {
  if (cp < 0x0600) return false;
  if (cp < 0x10000)
    return cp <= 0x0605 || cp == 0x06dd || cp == 0x070f || cp == 0x0890 ||
           cp == 0x0891 || cp == 0x08e2 || cp == 0x0d4e;
  return cp == 0x110bd || cp == 0x110cd || cp == 0x111c2 || cp == 0x111c3 ||
         cp == 0x113d1 || cp == 0x1193f || cp == 0x11941 ||
         (cp >= 0x11a84 && cp <= 0x11a89) || cp == 0x11d46 || cp == 0x11f02;
}

// Control, CR and LF take priority over GB9b (including tabs and isolates).
[[nodiscard]] constexpr bool stops_prepend(char32_t cp) {
  return cp <= 0x001f || (cp >= 0x007f && cp <= 0x009f) || cp == 0x00ad ||
         cp == 0x061c || cp == 0x180e || cp == 0x200b || cp == 0x200e || cp == 0x200f ||
         (cp >= 0x2028 && cp <= 0x202e) || (cp >= 0x2060 && cp <= 0x206f) ||
         cp == 0xfeff || (cp >= 0xfff0 && cp <= 0xfffb) ||
         (cp >= 0x13430 && cp <= 0x1343f) || (cp >= 0x1bca0 && cp <= 0x1bca3) ||
         (cp >= 0x1d173 && cp <= 0x1d17a) || (cp >= 0xe0000 && cp <= 0xe001f) ||
         (cp >= 0xe0080 && cp <= 0xe00ff) || (cp >= 0xe01f0 && cp <= 0xe0fff);
}

} // namespace cgpui::detail
