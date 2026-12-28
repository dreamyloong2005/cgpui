#pragma once

#include "grid_wpt_atomic_baselines.hpp"

#include <algorithm>
#include <numeric>

namespace grid_wpt {

// Block-axis geometry of fixed 1em inline blocks with a zero strut. A
// table exports the baselines of its first and last rows, not the last
// line of each cell. Grid performs all item alignment and placement.
inline Box table_metrics(const Box& b) {
  const bool vertical = b.get("vertical") != 0;
  const auto atom = [vertical](float em) { return vertical ? em / 2 : em; };
  const auto count = [](float n) {
    if (!(n >= 1 && n <= 6 && static_cast<int>(n) == n))
      throw std::runtime_error("invalid table dimension");
    return static_cast<int>(n);
  };
  const int rows = count(b.get("table_rows"));
  const int columns = count(b.get("table_columns"));
  std::vector<float> widths(columns);
  const float caption = b.get("caption_size") + 2 * b.get("caption_margin");
  float height = b.get("caption_before") * caption;
  float first = 0, last = 0;
  for (int r = 0; r < rows; ++r) {
    const bool aligned = b.values.at("aligned_" + std::to_string(r)) != 0;
    float before = 0, after = 0, row_size = 0, min_edge = 0;
    for (int c = 0; c < columns; ++c) {
      const auto suffix = "_" + std::to_string(r * columns + c);
      const float edge = b.get("cell_padding") + b.values.at("border" + suffix);
      const float em = b.values.at("font" + suffix);
      const float lines = b.values.at("lines" + suffix);
      if (lines < 0 || aligned != (lines > 0) || em <= 0 || edge < 0)
        throw std::runtime_error("unsupported table cell contents");
      const float content = std::max(b.get("cell_min_inline"), lines ? em : 0);
      widths[c] = std::max(widths[c], content + 2 * edge);
      const float size = lines * em + 2 * edge;
      min_edge = c ? std::min(min_edge, edge) : edge;
      row_size = std::max(row_size, size);
      if (aligned) {
        const float baseline = edge + atom(em);
        before = std::max(before, baseline);
        after = std::max(after, size - baseline);
      }
    }
    // CSS Tables §3.10.2: absent baseline-aligned cells, use the lowest
    // content edge. An empty cell's intrinsic height excludes min-height.
    last = height + (aligned ? before : row_size - min_edge);
    if (!r) first = last;
    height += std::max(row_size, before + after);
  }
  height += b.get("caption_after") * caption;
  return baseline_box(b, std::accumulate(widths.begin(), widths.end(), 0.F), height, first, last);
}

} // namespace grid_wpt
