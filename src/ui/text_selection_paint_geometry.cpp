#include "text_selection_paint_geometry.hpp"
#include "cgpui/renderer/text/text_visual_lines.hpp"

#include <algorithm>

namespace cgpui {
namespace {

float text_line_x_for_byte_offset(
    const TextMeasurement& measurement,
    const TextWrapLine& line,
    std::size_t byte_offset) {
  return line.origin.x + text_visual_caret_x(measurement, line.column_start, line.column_end, byte_offset);
}

template<class Emit>
void visit_selected_rects(Rect bounds, const TextMeasurement& measurement,
                          const TextWrapLayout& layout, std::size_t start, std::size_t end, Emit emit) {
  for (const auto& line : layout.lines) {
    const auto a = std::max(start, line.byte_start);
    const auto b = std::min(end, line.byte_end);
    if (a >= b) continue;
    // A single logical range may be disjoint on screen. Do not subtract
    // two carets: the two boundary positions can even be identical.
    for (auto range : text_visual_ranges(measurement, line.column_start, line.column_end, a, b)) {
      const Rect rect{{bounds.origin.x + line.origin.x + range.x, bounds.origin.y + line.origin.y},
                      {range.width, line.metrics.line_height}};
      emit(rect, line, TextSelectionRange{a, b, false});
    }
  }
}

} // namespace

std::vector<TextRangeLineRect> text_range_line_rects(
    Rect bounds,
    const TextMeasurement& measurement,
    const TextWrapLayout& wrap_layout,
    std::size_t start,
    std::size_t end) {
  std::vector<TextRangeLineRect> rects;
  visit_selected_rects(bounds, measurement, wrap_layout, start, end,
      [&](Rect rect, const TextWrapLine& line, TextSelectionRange) {
        rects.push_back({rect, rect.origin.y + line.metrics.baseline, measurement.shape_run.font_metrics});
      });
  return rects;
}

void paint_text_selection_ranges(
    PaintList& paint_list,
    Rect bounds,
    Color color,
    std::string_view text,
    const FontDescriptor& font,
    float font_size,
    DpiScale scale,
    TextSelectionRange selection) {
  if (selection.collapsed) {
    return;
  }

  const auto measurement = measure_text(text, font, font_size, scale);
  paint_text_selection_ranges(paint_list, bounds, color, measurement,
                              wrap_text_measurement(measurement, bounds.size.width), selection);
}

void paint_text_selection_ranges(
    PaintList& paint_list, Rect bounds, Color color, const TextMeasurement& measurement,
    const TextWrapLayout& wrap_layout, TextSelectionRange selection) {
  visit_selected_rects(bounds, measurement, wrap_layout, selection.start, selection.end,
      [&](Rect rect, const TextWrapLine&, TextSelectionRange range) {
        paint_list.fill_text_selection(rect, color, range, measurement.shape_run.font_size);
      });
}

void paint_text_caret_geometry(
    PaintList& list, Rect bounds, Color color, const TextMeasurement& measurement,
    const TextWrapLayout& layout, std::size_t byte_offset) {
  list.fill_text_caret(text_caret_rect(bounds.origin, measurement, layout, byte_offset),
                       color, byte_offset, measurement.shape_run.font_size);
}

void paint_text_caret_geometry(
    PaintList& paint_list,
    Rect bounds,
    Color color,
    std::string_view text,
    const FontDescriptor& font,
    float font_size,
    DpiScale scale,
    std::size_t byte_offset,
    std::optional<TextCaretAffinity> affinity) {
  paint_list.fill_text_caret(
      text_caret_rect(bounds, text, font, font_size, scale, byte_offset, affinity),
      color,
      byte_offset,
      font_size);
}

Rect text_caret_rect(
    Rect bounds,
    std::string_view text,
    const FontDescriptor& font,
    float font_size,
    DpiScale scale,
    std::size_t byte_offset,
    std::optional<TextCaretAffinity> affinity) {
  const auto measurement = measure_text(text, font, font_size, scale);
  return text_caret_rect(bounds.origin, measurement, wrap_text_measurement(measurement, bounds.size.width),
                         byte_offset, affinity);
}

Rect text_caret_rect(Point origin, const TextMeasurement& measurement,
                     const TextWrapLayout& wrap_layout, std::size_t byte_offset,
                     std::optional<TextCaretAffinity> affinity) {
  if (affinity) {
    if (auto location = text_visual_location(measurement, wrap_layout.lines, {byte_offset, *affinity})) {
      location->caret.origin.x += origin.x;
      location->caret.origin.y += origin.y;
      return location->caret;
    }
  }
  const TextWrapLine* caret_line = wrap_layout.lines.empty()
      ? nullptr
      : &wrap_layout.lines.back();
  for (const TextWrapLine& line : wrap_layout.lines) {
    if (byte_offset >= line.byte_start && byte_offset <= line.byte_end) {
      caret_line = &line;
      break;
    }
  }

  const float x = caret_line == nullptr
      ? 0.0F
      : text_line_x_for_byte_offset(measurement, *caret_line, byte_offset);
  const float y = caret_line == nullptr ? 0.0F : caret_line->origin.y;
  const float height = caret_line == nullptr
      ? measurement.shape_run.font_size
      : caret_line->metrics.line_height;
  return Rect{
      .origin = {.x = origin.x + x, .y = origin.y + y},
      .size = {.width = 1.0F, .height = height},
  };
}

} // namespace cgpui
