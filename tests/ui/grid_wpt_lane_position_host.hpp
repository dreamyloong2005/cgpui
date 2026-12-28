#pragma once

#include "grid_wpt_lane_track_host.hpp"
#include "grid_wpt_lane_control_line.hpp"
#include "grid_wpt_frame.hpp"

namespace grid_wpt {

inline bool lane_position_request(const Request& r) {
  return r.property.starts_with("lane-position") ||
         (r.property == "lane-frame" && r.boxes.front().get("lane_position_frame"));
}

inline std::string lane_position_host(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() < 2 || r.boxes.size() > 64)
    throw std::runtime_error("invalid out-of-flow lane host");
  const auto& b = r.boxes.front();
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(b)});
  std::vector<Box> leaves;
  const auto node = [&](const Box& n) {
    std::unique_ptr<StyledElement> child;
    if (n.values.contains("max_content")) {
      if (n.get("absolute") && !n.get("forced_lines"))
        throw std::runtime_error("unexpected positioned intrinsic content");
      child = std::make_unique<AhemBox>(n, style_for(n));
    } else child = std::make_unique<StyledElement>(style_for(n));
    configure(*child, n, checked(parse_grid_placement(n.css, r.context)));
    return child;
  };
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    auto n = r.boxes[i];
    if (n.get("paint_label")) lane_position_label(n);
    if (n.get("control_line")) {
      if (n.get("child_count") != 1 || n.get("absolute") || !b.get("control_panel"))
        throw std::runtime_error("invalid lane control line");
      auto host = std::make_unique<LaneControlLine>(n, r.boxes.at(++i));
      configure(*host, n, checked(parse_grid_placement(n.css, r.context)));
      root.children().push_back(std::move(host));
    } else if (n.get("block_anchor")) {
      if (n.get("child_count") != 1 || n.get("absolute") || !r.boxes.at(i+1).get("absolute"))
        throw std::runtime_error("invalid static positioning host");
      auto host = std::make_unique<LaneAnchor>(n);
      configure(*host, n, checked(parse_grid_placement(n.css, r.context)));
      host->children().push_back(node(r.boxes.at(++i)));
      root.children().push_back(std::move(host));
      n.values.erase("child_count");
    } else {
      if (n.values.contains("child_count")) throw std::runtime_error("unexpected nested lane box");
      root.children().push_back(node(n));
    }
    leaves.push_back(std::move(n));
  }
  if (r.property == "lane-position-grid" || b.get("native_lane_frame")) return lane_track_host(r, root);
  if (r.context.profile != GridCssProfile::lanes) throw std::runtime_error("expected grid-lanes");
  const auto flush = [&] { lane_position_flush(r, root, leaves); };
  flush();
  if (!r.to.empty()) {
    if (leaves.size() != 3 || !leaves.back().get("absolute"))
      throw std::runtime_error("unexpected lane reflow targets");
    const auto before = lane_position_bounds(root);
    if (r.to == "grid-row:2/3") {
      configure(*root.children().back(), leaves.back(), checked(parse_grid_placement(r.to, r.context)));
    } else if (r.to == "height") {
      leaves[0].values["height"] = b.values.at("next_height");
    } else if (r.to == "query" && b.get("query_min")) {
      leaves[1].values["height"] = b.values.at("next_height");
      const auto initial = root.children().back()->layout_bounds().value().size;
      flush();
      if (initial.width == root.children().back()->layout_bounds().value().size.width)
        throw std::runtime_error("query did not switch containing blocks");
      auto p = root.children().back()->grid_placement();
      p.limits.height = GridItemLimit{b.values.at("next_child_height")};
      root.children().back()->set_grid_placement(std::move(p));
    } else throw std::runtime_error("unknown lane reflow mutation");
    flush();
    if (before == lane_position_bounds(root)) throw std::runtime_error("missing lane reflow");
  }
  if (r.property == "lane-frame") return framed_paint(r, root, {});
  return r.property == "lane-position-paint" ? paint(root) : lane_position_bounds(root);
}

} // namespace grid_wpt
