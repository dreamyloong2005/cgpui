#pragma once

#include "flex_wpt_relayout.hpp"
#include "flex_wpt_scroll_overlay.hpp"

namespace flex_wpt::position_detail {

inline std::string history(std::istream& in) {
  using namespace cgpui;
  std::size_t index;
  if (!(in >> index)) throw std::runtime_error("missing history index");
  const auto initial = parent_constraints(in);
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  (void)tree->layout(initial);
  const auto* host = nodes.at(index);
  const auto before = flex_scroll_metrics(*host);
  if (!before) throw std::runtime_error("no initial scrollport");
  const auto next = parent_constraints(in);
  nodes.clear();
  update_node(in, *tree, nodes, 0);
  if (!(in >> std::ws).eof() || nodes.at(index) != host) throw std::runtime_error("changed history host");
  (void)tree->layout(next);
  PaintList list;
  tree->paint(list);
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << '|' << before->max_offset.x << ' '
      << before->max_offset.y << ' ';
  scroll_detail::overlay(list, *host, out);
  out << '|';
  visual_detail::stream(out, list);
  return out.str();
}

} // namespace flex_wpt::position_detail
