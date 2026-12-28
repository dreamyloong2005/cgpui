#pragma once

#include <string_view>

namespace cgpui::detail {

// Hard breaks are independent columns, including next to a mark or ZWJ.
[[nodiscard]] constexpr bool text_hard_break(char32_t cp) {
  return cp == U'\r' || cp == U'\n';
}

[[nodiscard]] constexpr bool inside_crlf(std::string_view text, std::size_t offset) {
  return offset && offset < text.size() && text[offset - 1] == '\r' && text[offset] == '\n';
}

} // namespace cgpui::detail
