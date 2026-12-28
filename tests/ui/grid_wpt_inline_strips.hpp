#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"

namespace grid_wpt {

// An inline formatting context for top- or baseline-aligned atomic grids
// separated by collapsible spaces. Retain each local paint, including
// content below the viewport, and report its actual inline origin.
inline std::string inline_strips(const Request& r) {
  using namespace cgpui;
  const auto& host = r.boxes.front();
  const auto font = measure_text(" ", FontDescriptor{.family="monospace"}, r.context.em);
  const float gap = font.logical_size.width, height = host.get("strut", -1);
  const float ascent = font.line_metrics.baseline + (height - font.line_metrics.line_height) / 2;
  const float available = host.get("available_width");
  if (r.kind != "reftest" || !(height >= 0 && available > 0 && gap > 0 && std::isfinite(ascent)))
    throw std::runtime_error("invalid inline Grid strip");
  struct Frame { float x, baseline; Size size; bool top; std::string ink; };
  std::vector<Frame> line;
  float x = 0, y = 0;
  std::ostringstream output;
  output << std::setprecision(std::numeric_limits<float>::max_digits10);
  const auto flush = [&] {
    float above = ascent, below = height - ascent, tallest = 0;
    for (const auto& f : line) {
      if (f.top) tallest = std::max(tallest, f.size.height);
      else {
        above = std::max(above, f.baseline);
        below = std::max(below, f.size.height - f.baseline);
      }
    }
    for (const auto& f : line) {
      output << f.x << ' ' << y + (f.top ? 0 : above - f.baseline) << ' '
             << f.size.width << ' ' << f.size.height << ':' << f.ink << '\n';
    }
    y += std::max(tallest, above + below);
    line.clear();
    x = 0;
  };
  Images images;
  for (std::size_t i = 1; i < r.boxes.size();) {
    const auto& box = r.boxes[i];
    auto child = build_item(r, i, images);
    auto& grid = dynamic_cast<GridElement&>(*child);
    LayoutInput input;
    input.constraints.max_size.width = available;
    const auto layout = grid.layout_grid(input);
    const auto size = layout.box.size;
    const auto baseline = grid.block_baseline().value_or(size.height);
    if (layout.subgrids.size() != 1 || !(size.width > 0 && size.width <= available &&
        size.height > 0 && std::isfinite(baseline)))
      throw std::runtime_error("invalid subgrid or inline metrics");
    if (!line.empty()) {
      if (!box.get("space_before")) throw std::runtime_error("missing space between inline grids");
      if (x + gap + size.width > available) flush();
      else x += gap;
    }
    line.push_back({x, baseline, size, box.get("align_top") != 0, paint(grid, images)});
    x += size.width;
  }
  flush();
  return output.str();
}

} // namespace grid_wpt
