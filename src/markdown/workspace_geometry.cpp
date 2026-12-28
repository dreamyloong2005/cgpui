#include "workspace_internal.hpp"
#include "cgpui/renderer/text/text_visual.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::markdown {

// Workspace rows and cells pan horizontally instead of wrapping. Advance by
// shaped graphemes, including the split advances of ligatures, exactly as in
// hit_test_text_position. Measuring substrings would lose kerning and context.
Rect Workspace::State::line_caret(Rect rect, const TextMeasurement& line, std::size_t byte,
                                   TextCaretAffinity affinity) {
  const auto x = text_visual_caret_x(line, 0, line.grapheme_columns.size(), byte, affinity);
  return {{rect.origin.x + x, rect.origin.y}, {1, line.line_metrics.line_height}};
}

TextVisualCaret Workspace::State::line_hit(Rect rect, const TextMeasurement& line, Point p) {
  const auto hit = hit_test_text_position(line, rect, p);
  const auto byte = hit.byte_offset;
  const auto& text = line.shape_run.text;
  if (!byte || byte == text.size() || detail::cursor_restart(text, byte)) return {byte, hit.affinity};
  // Markdown keeps skin tones attached to their base. A renderer boundary
  // can therefore fall inside one editor stop. Compare the whole advance
  // instead of always falling back to the left edge of the emoji.
  for (std::size_t begin = 0; begin < byte;) {
    const auto end = detail::next_cursor(text, begin);
    if (end > byte) {
      // The next logical letter can have its leading edge on the far
      // side of an RTL span. Use the emoji's own visual extent instead.
      const auto parts = text_visual_ranges(line, 0, line.grapheme_columns.size(), begin, end);
      if (parts.empty()) return {begin};
      const auto left = rect.origin.x + parts.front().x;
      const auto right = rect.origin.x + parts.back().x + parts.back().width;
      const auto middle = (left + right) * .5F;
      const bool rtl = line_caret(rect, line, begin, TextCaretAffinity::downstream).origin.x > middle;
      if (rtl ? p.x >= middle : p.x <= middle) return {begin};
      return {end, TextCaretAffinity::upstream};
    }
    begin = end;
  }
  return {byte, hit.affinity};
}

void Workspace::State::paint_selection(PaintList& list, Rect rect, std::string_view text, float size,
                                        std::size_t a, std::size_t b, Color ink,
                                        std::span<const RichTextRun> runs, const TextMeasurement* measured) const {
  if (a == b) return;
  std::optional<TextMeasurement> owned;
  const auto& line = measured ? *measured : owned.emplace(measure_rich_text(text, runs, theme.font, size, scale));
  const auto [start, end] = std::minmax(a, b);
  for (auto range : text_visual_ranges(line, 0, line.grapheme_columns.size(), start, end))
    list.fill_text_selection({{rect.origin.x + range.x, rect.origin.y}, {range.width, size + 4}},
                             ink, {start, end, false}, size);
}

} // namespace cgpui::markdown
