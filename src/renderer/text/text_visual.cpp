#include "text_visual_internal.hpp"
#include "text_bidi_internal.hpp"
#include "cgpui/renderer/text/text_visual_lines.hpp"

#include <algorithm>

namespace cgpui {
namespace detail {

std::vector<VisualSpan> visual_spans(VisualSource source, std::size_t first, std::size_t end) {
  // Paragraph L1 has already run, including any context beyond the
  // viewport. Only a break inside the measurement introduces a new end.
  auto limit = end;
  const BidiParagraph paragraph{source.run.text, source.run.direction};
  const BidiColumns columns{source.columns, {}};
  if (end < columns.size())
    while (limit > first && text_bidi_whitespace(paragraph, columns[limit - 1])) --limit;
  const std::uint8_t base = source.run.direction == TextShapingDirection::right_to_left ? 1 : 0;
  std::vector<VisualSpan> spans;
  auto it = std::ranges::upper_bound(source.runs, first, {}, &TextBidiRun::column_end);
  for (; it != source.runs.end() && it->column_start < limit; ++it) {
    spans.push_back({std::max(first, it->column_start), std::min(limit, it->column_end), it->embedding_level});
  }
  if (limit < end) spans.push_back({limit, end, base});
  reorder_visual_spans(spans);
  return spans;
}

void reorder_visual_spans(std::vector<VisualSpan>& spans) {
  // L2 on spans. Traversing each odd span backwards supplies the within-
  // span reversals. Even subruns (e.g. numbers) stay in logical order.
  std::uint8_t max_level = 0;
  for (const auto& span : spans) max_level = std::max(max_level, span.level);
  for (auto level = max_level; level > 0; --level) {
    for (auto start = spans.begin(); start != spans.end();) {
      if (start->level < level) { ++start; continue; }
      auto next = start + 1;
      while (next != spans.end() && next->level >= level) ++next;
      std::reverse(start, next);
      start = next;
    }
  }
}
} // namespace detail

float text_visual_caret_x(const TextMeasurement& m, std::size_t first, std::size_t end,
                          std::size_t byte) {
  return text_visual_caret_x(m, first, end, byte, TextCaretAffinity::downstream);
}

float text_visual_caret_x(const TextMeasurement& m, std::size_t first, std::size_t end,
                          std::size_t byte, TextCaretAffinity affinity) {
  const auto& columns = m.grapheme_columns;
  if (first >= end || end > columns.size()) return 0;
  const bool trailing = byte >= columns[end - 1].byte_end ||
      (affinity == TextCaretAffinity::upstream && byte > columns[first].byte_start);
  float x = 0;
  detail::visit_visual_columns({m.shape_run, columns, m.bidi_runs}, first, end,
      [&](const TextGraphemeColumn& c, bool rtl) {
        const bool target = trailing
            ? byte > c.byte_start && (byte <= c.byte_end || c.column_end == end)
            : byte < c.byte_end && (byte >= c.byte_start || c.column_start == first);
        if (!target || rtl != trailing) x += c.advance;
        return !target;
      });
  return x;
}

std::optional<TextVisualCaret> text_visual_selection_edge(
    const TextMeasurement& m, std::size_t first, std::size_t end,
    std::size_t byte_start, std::size_t byte_end, bool right) {
  std::optional<TextVisualCaret> result;
  if (byte_start >= byte_end) return {};
  detail::visit_visual_columns({m.shape_run, m.grapheme_columns, m.bidi_runs}, first, end,
      [&](const TextGraphemeColumn& c, bool rtl) {
        if (byte_start >= c.byte_end || byte_end <= c.byte_start) return true;
        result = right != rtl ? TextVisualCaret{c.byte_end, TextCaretAffinity::upstream}
                              : TextVisualCaret{c.byte_start, TextCaretAffinity::downstream};
        return right;
      });
  return result;
}

std::vector<TextVisualRange> text_visual_ranges(
    const TextMeasurement& m, std::size_t first, std::size_t end,
    std::size_t byte_start, std::size_t byte_end) {
  std::vector<TextVisualRange> ranges;
  if (byte_start >= byte_end) return ranges;
  float x = 0;
  bool contiguous = false;
  detail::visit_visual_columns({m.shape_run, m.grapheme_columns, m.bidi_runs}, first, end,
      [&](const TextGraphemeColumn& c, bool) {
        if (c.advance <= 0) return true;
        const bool selected = byte_start < c.byte_end && c.byte_start < byte_end;
        if (selected && !contiguous) ranges.push_back({x, 0});
        x += c.advance;
        if (selected) ranges.back().width = x - ranges.back().x;
        contiguous = selected;
        return true;
      });
  return ranges;
}

} // namespace cgpui
