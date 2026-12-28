#pragma once

#include "cgpui/renderer/text/text_measurement.hpp"

#include <optional>

namespace cgpui {

// A horizontal viewport, not a new paragraph or a soft line. Resolve
// with the default LTR base, retaining only the requested UTF-8 bytes and
// their grapheme levels. All measurement offsets are local to those bytes.
class TextBidiWindow {
 public:
  static constexpr std::size_t max_paragraph_bytes = 64 * 1024;

  // No window for plain LTR, malformed UTF-8, empty, misaligned or over-budget input.
  // The caller can still measure its visible text independently.
  [[nodiscard]] static std::optional<TextBidiWindow> resolve(
      std::string_view paragraph, std::size_t begin, std::size_t end);

  // As if prefix + display + suffix were one paragraph. Each view must
  // be UTF-8 and the two seams must still be grapheme boundaries.
  [[nodiscard]] static std::optional<TextBidiWindow> resolve_display(
      std::string_view prefix, std::string_view display, std::string_view suffix);

  [[nodiscard]] TextMeasurement measure(
      FontDescriptor font = {}, float font_size = 16.0F, DpiScale scale = {}) const;

 private:
  TextBidiWindow() = default;
  std::string text_;
  std::vector<std::uint8_t> levels_;
};

} // namespace cgpui
