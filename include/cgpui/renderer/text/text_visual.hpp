#pragma once

#include "cgpui/renderer/text/text_hit_testing.hpp"
#include "cgpui/renderer/text/text_wrapping.hpp"

#include <optional>

namespace cgpui {

// Half-open logical column bounds for one line. All x coordinates are
// relative to the line origin, in logical pixels. Offsets are UTF-8 bytes.
struct TextVisualRange {
  float x = 0;
  float width = 0;
};

struct TextVisualCaret {
  std::size_t byte_offset = 0;
  TextCaretAffinity affinity = TextCaretAffinity::downstream;
  friend bool operator==(TextVisualCaret, TextVisualCaret) = default;
};

// Defaults to downstream. Logical line endpoints accept either affinity.
[[nodiscard]] float text_visual_caret_x(const TextMeasurement&, std::size_t first, std::size_t end,
                                        std::size_t byte_offset);
[[nodiscard]] float text_visual_caret_x(const TextMeasurement&, std::size_t first, std::size_t end,
                                        std::size_t byte_offset, TextCaretAffinity);
// Physical order; coincident stops with distinct bytes are still editable.
// No result on empty lines, at invalid stops or when stepping off this line.
[[nodiscard]] std::optional<TextVisualCaret> text_visual_step(
    const TextMeasurement&, std::size_t first, std::size_t end, TextVisualCaret from, bool right);
[[nodiscard]] std::optional<TextVisualCaret> text_visual_line_edge(
    const TextMeasurement&, std::size_t first, std::size_t end, bool right);

[[nodiscard]] std::vector<TextVisualRange> text_visual_ranges(
    const TextMeasurement& measurement, std::size_t first, std::size_t end,
    std::size_t byte_start, std::size_t byte_end);

// For links/styles also return the column under the pointer, if any.
[[nodiscard]] TextHitTestResult hit_test_text_position(
    const TextMeasurement& measurement, Rect bounds, Point point,
    std::optional<std::size_t>& column_byte);

// Paint remains in logical order. A caller needing pen order (e.g. strokes)
// may request indices into the result; an empty vector denotes identity.
[[nodiscard]] std::vector<TextGlyphPaint> text_glyph_paint_metadata(
    const TextMeasurement& measurement, std::span<const TextWrapLine> lines,
    Point origin, std::vector<std::size_t>* visual_order = nullptr);

} // namespace cgpui
