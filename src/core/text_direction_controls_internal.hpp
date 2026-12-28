#pragma once

namespace cgpui::detail {

// Unicode Bidi_Control. These characters affect ordering, not width;
// keep their UTF-8 offsets editable even next to a combining mark or ZWJ.
[[nodiscard]] constexpr bool text_direction_control(char32_t cp) {
  return cp == 0x061c || cp == 0x200e || cp == 0x200f ||
         (cp >= 0x202a && cp <= 0x202e) || (cp >= 0x2066 && cp <= 0x2069);
}

} // namespace cgpui::detail
