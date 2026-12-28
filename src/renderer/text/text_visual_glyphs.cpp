#include "text_visual_internal.hpp"
#include "text_glyph_paint_internal.hpp"
#include "text_measurement_internal.hpp"

#include <algorithm>
#include <string_view>

namespace cgpui {
namespace detail {
namespace {

std::vector<TextGlyphPaint> place(VisualSource source, std::span<const TextWrapLine> lines,
                                  Point origin, std::vector<std::size_t>* order) {
  const auto& run = source.run;
  std::vector<TextGlyphPaint> glyphs;
  glyphs.reserve(run.glyphs.size());
  if (order) order->reserve(run.glyphs.size());
  for (const auto& line : lines) {
    const auto limit = std::min(line.glyph_end, run.glyphs.size());
    if (line.glyph_start >= limit) continue;
    auto first = line.column_start, end = line.column_end;
    // The legacy glyph-range API doesn't require column indices. Recover
    // them from the glyph boundaries, including partial custom lines.
    const auto cols = source.columns;
    if (first >= end || end > cols.size() || cols[first].glyph_start != line.glyph_start ||
        cols[end - 1].glyph_end != limit) {
      const auto a = std::ranges::upper_bound(cols, line.glyph_start, {}, &TextGraphemeColumn::glyph_end);
      const auto b = std::ranges::lower_bound(cols, limit, {}, &TextGraphemeColumn::glyph_start);
      first = static_cast<std::size_t>(a - cols.begin());
      end = static_cast<std::size_t>(b - cols.begin());
    }
    const Point top{origin.x + line.origin.x, origin.y + line.origin.y};
    float pen = top.x;
    const auto base = glyphs.size();
    glyphs.resize(base + (limit - line.glyph_start));
    const auto paint = [&](std::size_t j) {
      const auto index = base + (j - line.glyph_start);
      write_text_glyph_paint(glyphs[index], run, j, pen, top, line.metrics.baseline);
      if (order) order->push_back(index);
      pen += run.glyphs[j].advance;
    };
    visit_visual_columns(source, first, end, [&](const TextGraphemeColumn& c, bool rtl) {
      // Empty continuation columns carry a share for hit testing. The
      // owner already paints the entire cluster, including that advance.
      const auto start = std::max(c.glyph_start, line.glyph_start);
      auto stop = std::min(c.glyph_end, limit);
      // A joined column can span independent shaping clusters. Reverse
      // those in RTL, never the glyphs (including marks) within a cluster.
      if (rtl && start < stop && run.glyphs[start].byte_offset != run.glyphs[stop - 1].byte_offset &&
          std::string_view(run.text).substr(c.byte_start, c.byte_end - c.byte_start).contains("\u200d")) {
        while (stop > start) {
          const auto after = stop;
          const auto offset = run.glyphs[--stop].byte_offset;
          while (stop > start && run.glyphs[stop - 1].byte_offset == offset) --stop;
          for (auto j = stop; j < after; ++j) paint(j);
        }
      } else {
        for (auto j = start; j < stop; ++j) paint(j);
      }
      return true;
    });
  }
  return glyphs;
}
} // namespace

std::vector<TextGlyphPaint> visual_glyph_paint(
    const TextShapeRun& run, std::span<const TextWrapLine> lines, Point origin) {
  const auto columns = build_text_grapheme_columns(run);
  const auto runs = build_text_bidi_runs(run, columns);
  return place({run, columns, runs}, lines, origin, nullptr);
}
} // namespace detail

std::vector<TextGlyphPaint> text_glyph_paint_metadata(
    const TextMeasurement& m, std::span<const TextWrapLine> lines, Point origin,
    std::vector<std::size_t>* visual_order) {
  if (visual_order) visual_order->clear();
  if (m.bidi_runs.empty() || (m.bidi_runs.size() == 1 && !m.bidi_runs.front().embedding_level))
    return detail::logical_glyph_paint(m.shape_run, lines, origin);
  return detail::place({m.shape_run, m.grapheme_columns, m.bidi_runs}, lines, origin, visual_order);
}
} // namespace cgpui
