#pragma once

#include "flex_wpt_boxes.hpp"
#include "flex_wpt_visual_ink.hpp"

namespace flex_wpt::panel_detail {

// Preserve native append_text children and every whitespace gap from the
// original tree. Only the fixture's measured inline blocks need a paint run.
inline std::string generated_panel(std::istream& in) {
  using namespace cgpui;
  const auto input = parent_constraints(in);
  const auto start = in.tellg();
  std::vector<Element*> nodes;
  auto tree = read_node(in, nodes, 0);
  if (nodes.size() < 2 || nodes.size() > 64 || !dynamic_cast<FlexElement*>(tree.get()))
    throw std::runtime_error("invalid generated panel");
  in.seekg(start);
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    int count;
    const auto b = read_box(in, i, i != 0, count);
    if (b.text.values.empty() || b.text.get("text_nbsp")) continue;
    if (b.text.get("text_anonymous")) {
      if (dynamic_cast<LabelElement&>(*nodes[i]).text() != ascii_run(b.text, "text_char_"))
        throw std::runtime_error("changed anonymous run");
      continue;
    }
    auto run = measured_text(b.text);
    const auto ink = b.style.foreground_color.value();
    run.values["paint_label"] = 1;
    run.values["ink_r"] = std::lround(255 * ink.r);
    run.values["ink_g"] = std::lround(255 * ink.g);
    run.values["ink_b"] = std::lround(255 * ink.b);
    dynamic_cast<grid_wpt::AhemBox&>(*nodes[i]).replace_text(std::move(run));
  }
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra generated fields");
  (void)tree->layout(input);
  PaintList list;
  tree->paint(list);
  std::ostringstream out;
  out << std::setprecision(9) << dump_bounds(nodes) << '|';
  visual_detail::stream(out, list);
  return out.str();
}

} // namespace flex_wpt::panel_detail
