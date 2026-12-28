#pragma once

#include "grid_wpt_alignment_scroll.hpp"
#include "grid_wpt_lane_line.hpp"

namespace grid_wpt {

// Independent single-line Flexbox match. No Grid sizing or baseline
// selection: one naturally sized row or column, no growing items, with
// a single possible shrink on the scroll item's initial layout.
inline float flex_container_baseline(cgpui::StyledElement& root, const Request& r,
                                      std::size_t first, float forced_width) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const bool column = b.get("column") != 0;
  std::vector<Size> sizes;
  float main = 0, cross = 0;
  for (const auto& child : root.children()) {
    LayoutInput input;
    if (forced_width > 0) {
      if (column || root.children().size() != 1 || !dynamic_cast<BaselineScroller*>(child.get()))
        throw std::runtime_error("invalid initial flex scroll width");
      input.constraints.max_size.width = forced_width;
    }
    const auto size = child->layout(input).size;
    sizes.push_back(size);
    if (r.boxes.at(first+sizes.size()-1).get("absolute")) continue;
    main += column ? size.height : size.width;
    cross = std::max(cross, column ? size.width : size.height);
  }
  const auto w = forced_width > 0 ? forced_width : b.get("width", column ? cross : main);
  const auto h = b.get("height", column ? main : cross);
  const auto& p = root.style().padding;
  const auto& e = root.style().border_width;
  const float left = e.left+p.left, top = e.top+p.top;
  const Size outer{left+w+p.right+e.right, top+h+p.bottom+e.bottom};
  if (main > (column ? h : w)) throw std::runtime_error("unsupported flex shrink");
  root.set_layout_bounds({{}, outer});
  std::optional<float> fallback, participant;
  float cursor = 0;
  for (std::size_t i = 0; i < sizes.size(); ++i) {
    auto& child = *root.children()[i];
    const auto& box = r.boxes.at(first+i);
    const auto used = sizes[i];
    Point at{left+(column ? 0 : cursor), top+(column ? cursor : 0)};
    if (box.get("absolute")) {
      child.place_layout({{left, top}, used});
      continue;
    }
    const auto align = box.css;
    const bool automatic = box.get("auto_top");
    if (automatic || align == "align-self:flow-end") at.y += std::max(0.F, h-used.height);
    child.place_layout({at, used});
    const auto& measure = dynamic_cast<const GridIntrinsicMeasurement&>(child);
    const float baseline = at.y + measure.grid_baseline(used, {}, false, false).value_or(
        used.height-box.get("margin_bottom"));
    if (!fallback) fallback = baseline;
    if (!column && !automatic && align == "align-self:baseline") {
      if (participant) throw std::runtime_error("multiple flex baseline participants");
      participant = baseline;
    }
    cursor += column ? used.height : used.width;
  }
  return participant.value_or(fallback.value_or(outer.height+b.get("outer_bottom")));
}

} // namespace grid_wpt
