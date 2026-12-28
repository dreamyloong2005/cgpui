#pragma once

#include "cgpui/renderer/text/text_visual.hpp"

namespace cgpui::detail {

struct VisualSource {
  const TextShapeRun& run;
  std::span<const TextGraphemeColumn> columns;
  std::span<const TextBidiRun> runs;
};

struct VisualSpan {
  std::size_t first, end;
  std::uint8_t level;
};

[[nodiscard]] std::vector<VisualSpan> visual_spans(
    VisualSource source, std::size_t first, std::size_t end);
void reorder_visual_spans(std::vector<VisualSpan>& spans);

// Visit logical grapheme indices from left to right in L2-ordered spans.
template<class Visitor>
void visit_visual_indices(std::span<const VisualSpan> spans, Visitor visit) {
  for (const auto& span : spans) {
    if (span.level & 1) {
      for (auto i = span.end; i > span.first;) if (!visit(--i, true)) return;
    } else {
      for (auto i = span.first; i < span.end; ++i) if (!visit(i, false)) return;
    }
  }
}

// Iterate left to right, never reversing an individual grapheme's glyphs.
// False stops early. The common unidirectional case needs no allocation.
template<class Visitor>
void visit_visual_columns(VisualSource source, std::size_t first, std::size_t end, Visitor visit) {
  if (first >= end || end > source.columns.size()) return;
  if (source.runs.empty() || (source.runs.size() == 1 && !source.runs[0].embedding_level)) {
    for (auto i = first; i < end; ++i) if (!visit(source.columns[i], false)) return;
    return;
  }
  visit_visual_indices(visual_spans(source, first, end),
      [&](std::size_t i, bool rtl) { return visit(source.columns[i], rtl); });
}

[[nodiscard]] std::vector<TextGlyphPaint> visual_glyph_paint(
    const TextShapeRun& run, std::span<const TextWrapLine> lines, Point origin);
[[nodiscard]] std::vector<TextGlyphPaint> logical_glyph_paint(
    const TextShapeRun& run, std::span<const TextWrapLine> lines, Point origin);

} // namespace cgpui::detail
