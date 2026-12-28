#pragma once

#include "grid_wpt_lane_baseline_reference.hpp"
#include "grid_wpt_lane_baseline_tree.hpp"
#include "grid_wpt_paint.hpp"

namespace grid_wpt {

// A single baseline-sharing flex line, or its independently positioned
// match. The baseline of an empty box is synthesized at the border end.
inline std::string lane_baseline_panel(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const bool wrapped = b.get("flex_host");
  const bool positioned = b.get("positioned");
  const auto& frame = r.boxes.at(wrapped ? 2 : 0);
  if (r.kind != "reftest" || r.boxes.size() > 24 || (wrapped && r.boxes.size() < 3))
    throw std::runtime_error("invalid lanes baseline tree");
  const auto count = static_cast<std::size_t>(wrapped ? frame.get("child_count") : r.boxes.size()-1);
  const bool reference = frame.get("columns") || frame.get("fixed_host");
  const auto tracks = reference ? GridTemplate::css() : checked(parse_grid_template(css, r.context));
  auto center = std::make_unique<GridElement>(tracks, StyleState{.base=style_for(frame)});
  const auto first = wrapped ? 3U : 1U;
  std::size_t next = first;
  while (wrapped ? center->children().size() < count : next < r.boxes.size())
    center->children().push_back(baseline_subject(r, next));
  const auto tile = reference ? column_reference(*center, frame) : layout_baseline_grid(*center, frame);
  PaintList list;
  Size size = tile.size;
  if (!wrapped) {
    center->paint(list);
  } else {
    StyledElement host(style_for(b));
    const auto& s = host.style();
    const auto& e = s.border_width;
    const auto& p = s.padding;
    const BaselineAxis axes(b);
    const float x = e.left + p.left, y = e.top + p.top;
    const bool last = b.get("last");
    auto& children = host.children();
    children.push_back(std::make_unique<LaneLine>(r.boxes.at(1)));
    children.push_back(std::move(center));
    if (r.boxes.size() == next + 1)
      children.push_back(std::make_unique<LaneLine>(r.boxes.back()));
    else if (r.boxes.size() != next)
      throw std::runtime_error("unknown flex siblings");
    std::vector<float> baselines;
    float ascent = 0, descent = 0, measured = 0;
    for (std::size_t i = 0; i < children.size(); ++i) {
      auto* line = dynamic_cast<LaneLine*>(children[i].get());
      const auto used = line ? line->layout({}).size : tile.size;
      const auto at = line ? line->grid_baseline(used, {}, last, axes.vertical) :
                             (last ? tile.last : tile.first);
      const auto logical = axes.swap(used);
      measured += logical.width + (i > 0 ? b.get("gap") : 0);
      baselines.push_back(at ? axes.distance(*at, logical.height) : logical.height);
      if (!positioned) {
        ascent = std::max(ascent, baselines.back());
        descent = std::max(descent, logical.height-baselines.back());
      }
    }
    const auto w = b.get("auto_inline") ? measured : b.get("width");
    const auto h = positioned ? frame.get("mt")+tile.size.height : ascent+descent;
    const Size logical{x+w+e.right+p.right, y+h+e.bottom+p.bottom};
    float cursor = 0;
    for (std::size_t i = 0; i < children.size(); ++i) {
      const auto dimensions = children[i]->layout_bounds()->size;
      const auto item = axes.swap(dimensions);
      Point where = axes.physical({x + cursor, y + ascent - baselines[i]}, item, logical);
      if (positioned) {
        if (i == 1) where = {x+frame.get("ml"), y+frame.get("mt")};
        else where = {e.left+r.boxes[1].get("abs_x"), e.top+r.boxes[1].get("abs_y")};
      }
      children[i]->place_layout({where, dimensions});
      cursor += item.width + b.get("gap");
    }
    if (!positioned && measured > w)
      throw std::runtime_error("flex shrink requires a separate layout pass");
    size = axes.swap(logical);
    host.set_layout_bounds({{}, size});
    host.paint(list);
  }
  std::ostringstream out;
  out << std::setprecision(9) << size.width << ' ' << size.height << " : " << paint_commands(list, {});
  return out.str();
}

} // namespace grid_wpt
