#pragma once

#include "grid_wpt_style.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

#include <algorithm>
#include <cmath>

namespace grid_wpt {

// One baseline-aligned inline-block and an optional empty span. This host
// owns the line strut; the grid owns its intrinsic sizing and cached baseline.
inline long place_inline_line(cgpui::StyledElement& line, const cgpui::GridElement& grid,
                              float em, float width) {
  using namespace cgpui;
  auto& block = *line.child();
  const auto size = block.layout_bounds().value().size;
  const auto strut = measure_text(" ", {}, em).line_metrics;
  const auto baseline = grid.block_baseline(true);
  if (!baseline || !std::isfinite(*baseline) || !(strut.baseline > 0))
    throw std::runtime_error("no exported grid or line baseline");
  const auto local = grid.layout_bounds().value().origin.y - block.layout_bounds()->origin.y;
  const float ascent = std::max(strut.baseline, local + *baseline);
  const float descent = std::max(strut.line_height - strut.baseline, size.height - local - *baseline);
  float used = size.width;
  if (line.children().size() == 2) {
    auto& span = *line.children().back();
    const auto zero = span.layout({}).size;
    span.place_layout({{used, ascent - strut.baseline}, zero});
    used += zero.width;
  }
  if (used > width) throw std::runtime_error("expected one inline line");
  block.place_layout({{0, ascent - (local + *baseline)}, size});
  line.set_layout_bounds({.size = {width, ascent + descent}});
  return std::lround(block.layout_bounds()->origin.y);
}

inline std::string relayout_inline(const Request& r) {
  using namespace cgpui;
  if (r.boxes.size() != 2) throw std::runtime_error("expected one aspect-ratio item");
  const auto& frame = r.boxes.front();
  const auto& item = r.boxes.back();
  auto child = std::make_unique<StyledElement>(style_for(item));
  auto placement = checked(parse_grid_placement(item.css, r.context));
  if (!placement.aspect_ratio) throw std::runtime_error("expected an aspect-ratio");
  configure(*child, item, placement);
  auto grid = std::make_unique<GridElement>(checked(parse_grid_template(r.css, r.context)));
  const auto* content = grid.get();
  grid->children().push_back(std::move(child));
  auto wrapper = std::make_unique<StyledElement>(Style{}, std::move(grid));
  StyledElement line(Style{}, std::move(wrapper));
  const float width = frame.get("frame_width");
  std::ostringstream out;
  for (float height : {frame.get("frame_height"), frame.get("new_height")}) {
    if (!(width > 0 && height > 0)) throw std::runtime_error("invalid inline viewport");
    // Measure the inline-block's intrinsic width before shrinking it to fit.
    LayoutInput probe;
    probe.constraints.max_size.height = height;
    const auto intrinsic = line.child()->layout(probe).size.width;
    if (!(intrinsic > 0)) throw std::runtime_error("missing intrinsic inline size");
    probe.constraints.max_size.width = std::min(intrinsic, width);
    (void)line.child()->layout(probe);
    out << place_inline_line(line, *content, r.context.em, width) << ' ';
  }
  // Rebuild just the line: read the cached grid baseline before any new
  // grid layout can overwrite it after the sibling mutation.
  line.children().push_back(std::make_unique<LabelElement>("", Style{}.with_font_size(r.context.em)));
  out << place_inline_line(line, *content, r.context.em, width);
  return out.str();
}

} // namespace grid_wpt
