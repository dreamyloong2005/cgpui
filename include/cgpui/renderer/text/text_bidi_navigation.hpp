#pragma once

#include "cgpui/renderer/text/text_bidi_window.hpp"
#include "cgpui/renderer/text/text_visual.hpp"

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace cgpui {

// Unwrapped LTR-base paragraph, in UTF-8 bytes. Only direction controls
// count as zero advance. No retained text, glyphs or pixel coordinates.
class TextBidiNavigation {
 public:
  static constexpr std::size_t max_paragraph_bytes = TextBidiWindow::max_paragraph_bytes;

  // No index for plain LTR, empty, malformed, multiline or over-budget text.
  [[nodiscard]] static std::optional<TextBidiNavigation> resolve(std::string_view paragraph);
  [[nodiscard]] bool contains(std::size_t byte) const;
  [[nodiscard]] std::optional<TextVisualCaret> step(TextVisualCaret from, bool right) const;
  [[nodiscard]] std::optional<TextVisualCaret> line_edge(bool right) const;
  [[nodiscard]] std::optional<TextVisualCaret> selection_edge(
      std::size_t byte_start, std::size_t byte_end, bool right) const;

 private:
  TextBidiNavigation() = default;
  struct Stop { std::uint32_t byte; TextCaretAffinity first, last; };
  struct Column { std::uint32_t left, right; };
  std::vector<Stop> stops_;
  std::vector<Column> columns_;
  // One-based visual stop for each (byte, affinity); zero is not a stop.
  std::vector<std::array<std::uint32_t, 2>> positions_;
};

} // namespace cgpui
