#pragma once

#include "flex_wpt_paint.hpp"
#include "flex_wpt_self_ink.hpp"

namespace flex_wpt::panel_detail {

// Lay out one document at a time. The position of the next line comes from
// this tree's own rendered size, never by copying a sibling document.
inline float paired_root(std::istream& in, std::ostream& out, cgpui::PaintList& list, float top) {
  using namespace cgpui;
  float gap, right;
  if (!(in >> gap >> right) || !(gap >= 0 && gap < 1024 && right >= 0 && right <= 800))
    throw std::runtime_error("invalid flow panel placement");
  const int steps = paint_steps(in);
  auto input = parent_constraints(in);
  auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  for (int i = 0; i < steps; ++i) {
    (void)tree->layout(input);
    input = parent_constraints(in);
    start = in.tellg();
    nodes.clear();
    update_node(in, *tree, nodes, 0);
  }
  if (nodes.empty() || nodes.size() > 64) throw std::runtime_error("invalid flow tree");
  in.seekg(start);
  std::vector<Box> boxes;
  int children;
  for (std::size_t i = 0; i < nodes.size(); ++i)
    boxes.push_back(read_box(in, i, i != 0, children));
  for (auto* node : nodes) paint_style(*node, in);
  const auto size = tree->layout(input).size;
  out << steps << ' ' << dump_bounds(nodes) << '|';
  tree->place_layout({{std::max(0.f, right - size.width), top}, size});
  tree->paint(list);
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    if (!boxes[i].text.get("text_em") || dynamic_cast<LabelElement*>(nodes[i])) continue;
    self_label(list, boxes[i], nodes[i]->layout_bounds().value());
  }
  return top + size.height + gap;
}

inline std::string paired_panel(std::istream& in) {
  int count;
  if (!(in >> count) || count < 1 || count > 16) throw std::runtime_error("invalid page count");
  cgpui::PaintList list;
  std::ostringstream out;
  out << std::setprecision(9);
  float top = 0;
  for (int i = 0; i < count; ++i) top = paired_root(in, out, list, top);
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra paired input");
  visual_detail::stream(out, list);
  return out.str();
}

} // namespace flex_wpt::panel_detail
