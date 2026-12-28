#pragma once

#include "cgpui/renderer/text/text_visual.hpp"

namespace cgpui {

// Layout-local coordinates in logical pixels, including the line origin.
struct TextVisualLocation {
  std::size_t line = 0;
  Rect caret;
};

// Collapse to the outside of the leftmost or rightmost selected column.
// Source endpoints can be coincident even for a nonempty visual range.
[[nodiscard]] std::optional<TextVisualCaret> text_visual_selection_edge(
    const TextMeasurement&, std::size_t first, std::size_t end,
    std::size_t byte_start, std::size_t byte_end, bool right);

// Pass consecutive lines wrapped from this measurement, in layout order.
// At a shared soft break upstream belongs to the preceding line; downstream
// belongs to the following line. Bytes inside a grapheme or CRLF are invalid.
[[nodiscard]] std::optional<TextVisualLocation> text_visual_location(
    const TextMeasurement& measurement, std::span<const TextWrapLine> lines, TextVisualCaret from);

// Physical left/right within a line. Right at the right edge enters the
// next line at its left edge; left at the left edge does the inverse.
// An empty line has one stop. Returns nullopt for invalid or missing stops.
[[nodiscard]] std::optional<TextVisualCaret> text_visual_step(
    const TextMeasurement& measurement, std::span<const TextWrapLine> lines,
    TextVisualCaret from, bool right);

} // namespace cgpui
