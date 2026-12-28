#pragma once

#include "flex_wpt_label_flow_text.hpp"
#include "flex_wpt_line_runs_widgets.hpp"
#include "flex_wpt_row_ink.hpp"

namespace flex_wpt::panel_detail {

inline std::string line_runs_panel(std::istringstream& in) {
  using namespace cgpui;
  int probes;
  if (!(in >> probes) || probes < -1 || probes > 8)
    throw std::runtime_error("invalid line run mode");
  std::ostringstream out;
  out << std::setprecision(9);
  // Isolated controls report their own unaltered intrinsic size and
  // baseline. Their optional atlas has no knowledge of a final origin.
  if (probes >= 0) {
    std::string query;
    if (!std::getline(in >> std::ws, query, '|')) throw std::runtime_error("missing measurement");
    out << layout_query(query);
    for (int i = 0; i < probes; ++i) {
      if (!std::getline(in >> std::ws, query, '|')) throw std::runtime_error("missing word");
      std::istringstream glyph(query);
      out << '|' << row_ink::glyph(glyph);
    }
    if (!(in >> std::ws).eof()) throw std::runtime_error("extra isolated labels");
    return out.str();
  }
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (!(in >> std::ws).eof() || nodes.empty() || nodes.size() > 32)
    throw std::runtime_error("invalid label tree");
  (void)tree->layout(input);
  if (auto* radio = dynamic_cast<ToggleControlElement*>(nodes.back())) decorate_radio(*radio);
  PaintList list;
  tree->paint(list);
  out << dump_bounds(nodes) << '|';
  if (dynamic_cast<ToggleControlElement*>(nodes.back()) || dynamic_cast<InputControl*>(tree.get())) {
    floated_widgets(out, list, nodes);
    return out.str();
  }
  // The text measurement host leaves ink to the Flex test harness. All
  // actual LabelElement and anonymous runs have already painted themselves.
  in.clear();
  in.seekg(start);
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    int count;
    auto b = read_box(in, i, i != 0, count);
    if (!dynamic_cast<grid_wpt::AhemBox*>(nodes[i])) continue;
    if (count || !b.text.get("text_em") || !b.style.foreground_color)
      throw std::runtime_error("invalid label paint host");
    flow_words(list, *nodes[i], b, *b.style.foreground_color, false);
  }
  visual_detail::stream(out, list);
  return out.str();
}

} // namespace flex_wpt::panel_detail
