#pragma once

#include "flex_wpt_figure_ink.hpp"
#include "flex_wpt_panel_words.hpp"

namespace flex_wpt::panel_detail {

inline std::string basis_panel(std::istringstream& in) {
  using namespace cgpui;
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (!(in >> std::ws).eof() || nodes.size() > 32)
    throw std::runtime_error("invalid intrinsic content panel");
  (void)tree->layout(input);
  PaintList list;
  tree->paint(list);
  // Inline runs are disjoint and overflow visibly, even with zero
  // content width/height. Wrap at the final CSS content edge; the generic
  // Grid AhemBox host only subtracts margin and padding, not Flex borders.
  in.clear();
  in.seekg(start);
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    int children;
    const auto b = read_box(in, i, i != 0, children);
    if (b.text.values.empty()) continue;
    if (children || !b.style.foreground_color || b.text.values.contains("glyph_r") ||
        b.text.get("text_em") || !dynamic_cast<grid_wpt::AhemBox*>(nodes[i]))
      throw std::runtime_error("invalid intrinsic Ahem run");
    words(list, *nodes[i], b, *b.style.foreground_color);
  }
  std::ostringstream out;
  figure_commands(out, list, nodes);
  return out.str();
}

} // namespace flex_wpt::panel_detail
