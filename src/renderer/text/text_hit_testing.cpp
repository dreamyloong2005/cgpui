#include "cgpui/renderer/text/text_hit_testing.hpp"
#include "text_visual_internal.hpp"

#include <algorithm>
#include <iterator>

namespace cgpui {
namespace {

TextSelectionDragDirection text_selection_drag_direction_for_offsets(
    std::size_t anchor_offset,
    std::size_t head_offset) {
  if (anchor_offset == head_offset) {
    return TextSelectionDragDirection::collapsed;
  }
  return anchor_offset < head_offset ? TextSelectionDragDirection::forward
                                     : TextSelectionDragDirection::backward;
}

} // namespace

TextHitTestResult hit_test_text_position(
    const TextMeasurement& measurement,
    Rect bounds,
    Point point) {
  std::optional<std::size_t> column;
  return hit_test_text_position(measurement, bounds, point, column);
}

TextHitTestResult hit_test_text_position(
    const TextMeasurement& m, Rect bounds, Point point, std::optional<std::size_t>& column_byte) {
  const auto& run = m.shape_run;
  const Point local{point.x - bounds.origin.x, point.y - bounds.origin.y};
  TextHitTestResult hit{.local_position = local, .inside_bounds = contains(bounds, point)};
  column_byte.reset();
  const auto& columns = m.grapheme_columns;
  bool over_line = local.y >= 0 && local.y < m.line_metrics.line_height;
  if (!columns.empty()) {
    std::size_t first = 0, end = columns.size();
    if ((bounds.size.width > 0 && run.total_advance > bounds.size.width) ||
        run.text.find_first_of("\r\n") != std::string::npos) {
      const auto layout = wrap_text_measurement(m, bounds.size.width);
      const auto it = std::ranges::upper_bound(layout.lines, local.y, {},
          [](const TextWrapLine& line) { return line.origin.y; });
      const auto& line = it == layout.lines.begin() ? layout.lines.front() : *std::prev(it);
      first = line.column_start;
      end = line.column_end;
      hit.byte_offset = line.byte_start;
      over_line = local.y >= line.origin.y && local.y < line.origin.y + line.metrics.line_height;
    }
    float x = 0;
    detail::visit_visual_columns({run, columns, m.bidi_runs}, first, end,
        [&](const TextGraphemeColumn& c, bool rtl) {
          const bool trailing = (local.x <= x + c.advance * .5F) == rtl;
          hit.byte_offset = trailing ? c.byte_end : c.byte_start;
          hit.affinity = trailing ? TextCaretAffinity::upstream : TextCaretAffinity::downstream;
          x += c.advance;
          if (local.x >= x) return true;
          if (local.x >= 0 && over_line) column_byte = c.byte_start;
          return false;
        });
    return hit;
  }
  // Legacy manually constructed measurements can lack column metadata.
  float x = 0;
  for (const auto& glyph : run.glyphs) {
    const auto before = x;
    x += glyph.advance;
    if (over_line && local.x >= before && local.x < x) column_byte = glyph.byte_offset;
    if (local.x <= before + glyph.advance * .5F) {
      hit.byte_offset = glyph.byte_offset;
      return hit;
    }
  }
  hit.byte_offset = run.glyphs.empty() ? 0 : run.byte_length;
  if (!run.glyphs.empty()) hit.affinity = TextCaretAffinity::upstream;
  return hit;
}

TextSelectionRange text_selection_range_from_points(
    const TextMeasurement& measurement,
    Rect bounds,
    Point anchor,
    Point head) {
  const std::size_t anchor_offset =
      hit_test_text_position(measurement, bounds, anchor).byte_offset;
  const std::size_t head_offset =
      hit_test_text_position(measurement, bounds, head).byte_offset;
  const std::size_t start = std::min(anchor_offset, head_offset);
  const std::size_t end = std::max(anchor_offset, head_offset);
  return TextSelectionRange{
      .start = start,
      .end = end,
      .collapsed = start == end,
  };
}

TextSelectionDrag text_selection_drag_from_offsets(
    std::size_t anchor_offset,
    std::size_t head_offset) {
  const std::size_t start = std::min(anchor_offset, head_offset);
  const std::size_t end = std::max(anchor_offset, head_offset);
  return TextSelectionDrag{
      .anchor_offset = anchor_offset,
      .head_offset = head_offset,
      .range =
          TextSelectionRange{
              .start = start,
              .end = end,
              .collapsed = start == end,
          },
      .direction =
          text_selection_drag_direction_for_offsets(anchor_offset, head_offset),
  };
}

TextSelectionDrag text_selection_drag_from_points(
    const TextMeasurement& measurement,
    Rect bounds,
    Point anchor,
    Point head) {
  const std::size_t anchor_offset =
      hit_test_text_position(measurement, bounds, anchor).byte_offset;
  const std::size_t head_offset =
      hit_test_text_position(measurement, bounds, head).byte_offset;
  return text_selection_drag_from_offsets(anchor_offset, head_offset);
}

TextSelectionGranularity text_selection_granularity_for_click_count(
    std::uint8_t click_count) {
  if (click_count >= 3U) {
    return TextSelectionGranularity::line;
  }
  if (click_count == 2U) {
    return TextSelectionGranularity::word;
  }
  return TextSelectionGranularity::caret;
}

} // namespace cgpui
