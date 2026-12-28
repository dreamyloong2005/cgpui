#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"
#include <algorithm>
#include <stdexcept>

namespace grid_wpt {

// A single baseline-aligned atomic inline and the body's invisible strut.
inline void report_inline_line(std::ostream& out, const Box& b, float height, float baseline) {
  out << ' ' << baseline;
  const float h = b.get("solo_strut");
  if (!h) return;
  const auto line = cgpui::measure_text(" ", {.family="monospace"}, b.get("solo_em")).line_metrics;
  const float strut = line.baseline + (h - line.line_height) / 2;
  const float ascent = std::max(strut, baseline);
  out << ' ' << ascent - baseline << ' ' << ascent + std::max(h - strut, height - baseline);
}

// A positioned underlay contributes nothing to this inline Grid's line.
// With no first baseline the host uses the Grid's bottom edge.
inline void align_inline_grid(cgpui::GridElement& grid) {
  const auto baseline = grid.block_baseline().value_or(grid.layout_bounds().value().size.height);
  const auto strut = cgpui::measure_text(" ").line_metrics.baseline;
  grid.offset_layout({0, std::max(strut - baseline, 0.0F)});
}

// Horizontal, fixed-width inline grids separated by collapsed Ahem spaces.
// Grid §11.6 delegates baseline synthesis for an empty grid to its host:
// here the bottom margin edge, not the border edge used by a grid parent.
inline void layout_ahem_line(cgpui::GridElement& host, float em, float width) {
  float ascent = em * 0.8F, descent = em * 0.2F;
  for (const auto& item : host.children()) {
    const auto* grid = dynamic_cast<const cgpui::GridElement*>(item.get());
    if (!grid) throw std::runtime_error("expected an inline grid");
    const auto size = grid->layout({}).size;
    const float baseline = grid->block_baseline().value_or(size.height);
    ascent = std::max(ascent, baseline);
    descent = std::max(descent, size.height - baseline);
  }
  float x = 0;
  for (const auto& item : host.children()) {
    const auto& grid = static_cast<const cgpui::GridElement&>(*item);
    const auto size = grid.layout_bounds().value().size;
    grid.place_layout({{x, ascent - grid.block_baseline().value_or(size.height)}, size});
    x += size.width + em;
  }
  if (x - em > width) throw std::runtime_error("inline grids exceeded definite line width");
  host.set_layout_bounds({.size = {width, ascent + descent}});
}

} // namespace grid_wpt
