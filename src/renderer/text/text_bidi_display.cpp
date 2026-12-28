#include "cgpui/renderer/text/text_bidi_window.hpp"
#include "cgpui/core/utf8.hpp"
#include "text_bidi_internal.hpp"
#include "text_grapheme_cursor_internal.hpp"
#include "text_shaping_native_internal.hpp"

#include <array>

namespace cgpui {

std::optional<TextBidiWindow> TextBidiWindow::resolve_display(
    std::string_view prefix, std::string_view display, std::string_view suffix) {
  if (display.empty() || display.size() > max_paragraph_bytes ||
      prefix.size() > max_paragraph_bytes - display.size() ||
      suffix.size() > max_paragraph_bytes - display.size() - prefix.size()) return {};
  const std::array parts{prefix, display, suffix};
  bool directional = false;
  for (const auto part : parts) {
    if (!utf8::valid(part)) return {};
    directional |= detail::text_may_need_bidi({part, TextShapingDirection::left_to_right});
  }
  if (!directional) return {};

  // The draft may change the first strong character of an enclosing
  // isolate, a bracket pair, or the graphemes at either cut. Never
  // splice old levels or treat each piece as a new paragraph.
  detail::GraphemeCursor cursor;
  std::vector<std::size_t> scalar_ends, display_ends;
  std::size_t base = 0;
  for (std::size_t i = 0; i < parts.size(); ++i) {
    for (std::size_t at = 0, length; at < parts[i].size();) {
      const auto cp = text_shaping_decode_utf8(parts[i], at, &length);
      const auto start = cursor.starts_column(cp);
      if (!at && !start) return {};
      if (i == 1 && start && at) display_ends.push_back(at);
      at += length;
      scalar_ends.push_back(base + at);
    }
    base += parts[i].size();
  }
  display_ends.push_back(display.size());
  TextBidiWindow result;
  result.text_ = display;
  result.levels_ = detail::bidi_display_levels(parts, scalar_ends, display_ends);
  return result;
}

} // namespace cgpui
