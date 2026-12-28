#pragma once

#include "cgpui/ui/paint.hpp"

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace cgpui {

[[nodiscard]] Rect text_caret_rect(
    Rect bounds,
    std::string_view text,
    const FontDescriptor& font,
    float font_size,
    DpiScale scale,
    std::size_t byte_offset,
    std::optional<TextCaretAffinity> affinity = {});

// One contiguous visual fragment of a byte range: the line-height rect and the
// absolute baseline y, plus the primary face metrics of the run.
struct TextRangeLineRect {
  Rect rect;
  float baseline = 0.0F;
  TextFontMetrics font_metrics;
};

[[nodiscard]] std::vector<TextRangeLineRect> text_range_line_rects(
    Rect bounds,
    const TextMeasurement& measurement,
    const TextWrapLayout& layout,
    std::size_t start,
    std::size_t end);

// Composition decoration and IME placement reuse the same shaped lines.
[[nodiscard]] Rect text_caret_rect(
    Point origin, const TextMeasurement& measurement, const TextWrapLayout& layout,
    std::size_t byte_offset, std::optional<TextCaretAffinity> affinity = {});

void paint_text_selection_ranges(
    PaintList& list, Rect bounds, Color color, const TextMeasurement& measurement,
    const TextWrapLayout& layout, TextSelectionRange selection);

void paint_text_caret_geometry(
    PaintList& list, Rect bounds, Color color, const TextMeasurement& measurement,
    const TextWrapLayout& layout, std::size_t byte_offset);

void paint_text_selection_ranges(
    PaintList& paint_list,
    Rect bounds,
    Color color,
    std::string_view text,
    const FontDescriptor& font,
    float font_size,
    DpiScale scale,
    TextSelectionRange selection);

void paint_text_caret_geometry(
    PaintList& paint_list,
    Rect bounds,
    Color color,
    std::string_view text,
    const FontDescriptor& font,
    float font_size,
    DpiScale scale,
    std::size_t byte_offset,
    std::optional<TextCaretAffinity> affinity = {});

} // namespace cgpui
