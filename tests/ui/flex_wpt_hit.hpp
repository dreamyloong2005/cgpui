#pragma once

#include "flex_wpt_boxes.hpp"

namespace flex_wpt {

// Assign distinct numeric identities in source order. No DOM attributes,
// labels or target identities are available to the native hit test.
inline std::string hit_query(std::string_view request) {
  std::istringstream in{std::string(request)};
  cgpui::Point point;
  if (!(in >> point.x >> point.y) || !std::isfinite(point.x) || !std::isfinite(point.y))
    throw std::runtime_error("invalid hit point");
  const auto input = parent_constraints(in);
  std::vector<cgpui::Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra hit fields");
  for (std::size_t i = 0; i < nodes.size(); ++i) nodes[i]->assign_id({i + 1});
  (void)tree->layout(input);
  const auto id = tree->hit_test(point);
  return id.value ? std::to_string(id.value - 1) : "-1";
}

} // namespace flex_wpt
