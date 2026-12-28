#include "cgpui/renderer/text/text_visual_lines.hpp"

#include <algorithm>

namespace cgpui {
namespace {
using Lines = std::span<const TextWrapLine>;
using Affinity = TextCaretAffinity;

bool matches(const TextMeasurement& m, const TextWrapLine& line) {
  const auto& columns = m.grapheme_columns;
  const auto first = line.column_start, end = line.column_end;
  if (first > end || end > columns.size()) return false;
  const auto start = first == columns.size() ? m.shape_run.byte_length : columns[first].byte_start;
  return line.byte_start == start && line.byte_end == (end == first ? start : columns[end - 1].byte_end);
}

std::optional<std::size_t> locate(const TextMeasurement& m, Lines lines, TextVisualCaret from) {
  if (from.affinity != Affinity::upstream && from.affinity != Affinity::downstream) return {};
  const auto at = from.byte_offset;
  auto it = std::ranges::lower_bound(lines, at, {}, &TextWrapLine::byte_end);
  if (it == lines.end()) return {};
  if (from.affinity == Affinity::downstream && it->byte_end == at &&
      it->break_kind == TextWrapBreakKind::soft && it + 1 != lines.end() && it[1].byte_start == at) ++it;
  if (at < it->byte_start || !matches(m, *it)) return {};
  if (at != it->byte_end) {
    const auto columns = std::span{m.grapheme_columns}.subspan(it->column_start, it->column_end - it->column_start);
    if (!std::ranges::binary_search(columns, at, {}, &TextGraphemeColumn::byte_start)) return {};
  }
  return static_cast<std::size_t>(it - lines.begin());
}
} // namespace

std::optional<TextVisualLocation> text_visual_location(
    const TextMeasurement& m, Lines lines, TextVisualCaret from) {
  const auto index = locate(m, lines, from);
  if (!index) return {};
  const auto& line = lines[*index];
  const auto x = text_visual_caret_x(m, line.column_start, line.column_end, from.byte_offset, from.affinity);
  return TextVisualLocation{*index, {{line.origin.x + x, line.origin.y}, {1, line.metrics.line_height}}};
}

std::optional<TextVisualCaret> text_visual_step(
    const TextMeasurement& m, Lines lines, TextVisualCaret from, bool right) {
  const auto index = locate(m, lines, from);
  if (!index) return {};
  const auto& line = lines[*index];
  if (auto next = text_visual_step(m, line.column_start, line.column_end, from, right)) return next;
  if (right ? *index + 1 >= lines.size() : *index == 0) return {};
  const auto& other = lines[right ? *index + 1 : *index - 1];
  if (!matches(m, other)) return {};
  if (other.column_start == other.column_end) return TextVisualCaret{other.byte_start};
  return text_visual_line_edge(m, other.column_start, other.column_end, !right);
}

} // namespace cgpui
